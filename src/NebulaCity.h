// Nebula - 1.67 City: an ambience stage like Water and Cosmos, for a city at night. Seven beds (one
// scene leads, a few others sit under it) and four kinds of events, mixed into the synth bus after
// Cosmos and the Endless / Satellite layers (before the Black Hole, so the hole darkens them too).
// Original code by KD for Nebula (plan 2026-12-04, phase 3), written from scratch.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Beds (City Scene picks the lead; each scene adds one to three others quietly, crossfading in 1.5 s):
//   * Traffic: a deep road rumble, a wash of tyres, and cars that pass (3..7 s, panning across, brighter
//     and louder as they come close, an electric whine with a small pitch drop as they go by).
//   * Crowd: a murmur band plus four talkers: a glottal saw through two formant filters that jump from
//     vowel to vowel each syllable (0.09..0.28 s), in phrases with pauses; words never come through.
//   * Wind: two band-passed noises whose centre and level follow slow gusts, a low buffet, and a whistle
//     that sings in the strong gusts.
//   * Holo Hum: the hum of a projected sign: a buzzing harmonic hum on the drone's root (Root; Cosmos
//     Key = the share on the root, the rest on the 50 Hz mains), a slow beat, a band that scans its
//     harmonics, and a faint high shimmer that flickers.
//   * Plant: an industrial plant: machine rumble, a pump that thumps every 0.9..1.4 s with a metal
//     clack, a motor on the root, steam that hisses out now and then.
//   * Neon Buzz: tubes buzzing at twice the hum (a rectified wave), the ionised sizzle that rides on
//     it, and flickers (short dips) now and then.
//   * Rooftop: the city far below (a deep, wide roar), a roof fan beating its blades, its motor hum.
// Events (Event Rate: how often, 0 = none; Event Mix: which ones, from calm metal to alarms):
//   * Zap: an electric arc: a snap, crackle and a saturated buzz on a low key note, flickering 0.1..0.6 s.
//   * Flame: a gas flare: a low whoomp, a turbulent roar that opens and closes, crackle; 1.5..4 s.
//   * Siren: far away: a wail (slow sweep) or a two-tone between two key notes, swelling in and out
//     while it passes behind the blocks (6..11 s), with a little Doppler drop.
//   * Metal Clink: a struck bar (four modes at the free-bar ratios 1, 2.76, 5.40, 8.93) on a key note in
//     C6..C7, sometimes a dropped bolt bouncing 3..5 times.
// The bus: Distance (Close .. Far) closes a 12 dB/oct low-pass (16 kHz .. 1.1 kHz), lowers the level a
// little, narrows the image and sends to a short "street canyon" echo (97 / 141 ms, crossed); City Tone
// tilts around 900 Hz (50 % = flat); City Width is the M/S width; City Level x CITY on (50 ms fade) x the
// drone's presence (0.5 s in, 1.5 s out: silent a few seconds after the notes are released) x Mute City.
//
// Every random choice is a pure function of (seed, lane, chunk index): the same clock plays the same city,
// RE-EVOLVE (a new seed) another; block-size independent (gains, pitches and envelopes ramp linearly across
// the 32-sample chunk by absolute position; noise generators and filters run sample by sample). Nothing runs
// while the level is 0 (needsRun() false: the 1.66 output bit for bit while CITY is off); a bed whose scene
// gain reaches 0 is skipped and cleared. Realtime: the echo lines are allocated in prepare(); per sample only
// polynomial sines, one-poles, state-variable filters and two-pole resonators; exp / tan once per chunk. The
// four talkers, the four passing cars and the four modes of a clink run as 4-lane vectors (NEON on arm64, SSE
// on the desktop build; the scalar fallback, arm32 or -DNEBULA_SCALAR, does the same per lane).
#pragma once

#include "dsp/math.h"
#include "dsp/noise.h"
#include "NebulaSimd.h"
#include "NebulaStars.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nebula {

// ---- 4 lanes --------------------------------------------------------------------------------------------
#if NEBULA_SIMD
typedef F4 C4;
inline C4 c4(float x) { return f4splat(x); }
inline C4 c4wrap(C4 p) { return p >= 1.0f ? p - 1.0f : p; }
inline C4 c4abs(C4 x) { return f4abs(x); }
#else
struct C4
{
    float v[4];
    float& operator[](int i) { return v[i]; }
    float operator[](int i) const { return v[i]; }
};
inline C4 c4(float x) { return C4{{x, x, x, x}}; }
inline C4 operator+(C4 a, C4 b) { C4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] + b.v[i]; return r; }
inline C4 operator-(C4 a, C4 b) { C4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] - b.v[i]; return r; }
inline C4 operator*(C4 a, C4 b) { C4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] * b.v[i]; return r; }
inline C4 operator*(C4 a, float b) { C4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] * b; return r; }
inline C4 operator*(float a, C4 b) { C4 r; for (int i = 0; i < 4; ++i) r.v[i] = a * b.v[i]; return r; }
inline C4 operator-(float a, C4 b) { C4 r; for (int i = 0; i < 4; ++i) r.v[i] = a - b.v[i]; return r; }
inline C4 c4wrap(C4 p) { for (int i = 0; i < 4; ++i) if (p.v[i] >= 1.0f) p.v[i] -= 1.0f; return p; }
inline C4 c4abs(C4 x) { for (int i = 0; i < 4; ++i) x.v[i] = std::fabs(x.v[i]); return x; }
#endif
inline float c4sum(C4 v) { return (v[0] + v[1]) + (v[2] + v[3]); }

struct City
{
    static constexpr int kChunk = 32;
    static constexpr int kBeds = 7;     // Traffic, Crowd, Wind, Holo Hum, Plant, Neon Buzz, Rooftop
    enum Bed { kTraffic = 0, kCrowd, kWind, kHolo, kPlant, kNeon, kRoof };
    enum Ev { kZap = 0, kFlame, kSiren, kClink };

    // Settings (Nebula::readParams, audio thread, once a block).
    bool onT = false;
    float levelT = 0.7f;     // x Mute City
    int scene = 0;           // City Scene: the lead bed
    float toneT = 0.5f, widthT = 0.7f, distT = 0.4f;
    float rate = 0.3f, mix = 0.5f;
    float keyAmt = 0.8f;     // Cosmos Key: the share of the hum on the root, the chance an event lands on key notes

    // The beds of a scene (row = City Scene, column = bed).
    static constexpr float kScene[kBeds][kBeds] = {
        {1.00f, 0.25f, 0.15f, 0.00f, 0.00f, 0.12f, 0.00f},   // Traffic: street
        {0.30f, 1.00f, 0.00f, 0.10f, 0.00f, 0.20f, 0.00f},   // Crowd: market
        {0.00f, 0.00f, 1.00f, 0.00f, 0.00f, 0.00f, 0.25f},   // Wind: gusts
        {0.20f, 0.00f, 0.20f, 1.00f, 0.00f, 0.00f, 0.00f},   // Holo Hum: tower
        {0.00f, 0.00f, 0.15f, 0.12f, 1.00f, 0.00f, 0.00f},   // Plant: refinery
        {0.15f, 0.30f, 0.00f, 0.00f, 0.00f, 1.00f, 0.00f},   // Neon Buzz: signs
        {0.00f, 0.00f, 0.50f, 0.00f, 0.00f, 0.00f, 1.00f},   // Rooftop: high up
    };
    // Bed gains at full scene weight (calibrated: City Level 70 % with the defaults ~ the Water stage).
    static constexpr float kBedGain[kBeds] = {0.36f, 0.33f, 0.25f, 0.036f, 0.17f, 0.10f, 0.13f};
    // Event gains.
    static constexpr float kZapGain = 0.07f, kFlameGain = 0.17f, kSirenGain = 0.016f, kClinkGain = 0.30f;

    // Event Mix x (0 = calm metal .. 1 = alarms) -> the weight of each event: triangles around 0 / 0.3 / 0.65 / 1.
    static void mixWeights(float x, float w[4])
    {
        static constexpr float c[4] = {0.3f, 0.65f, 1.0f, 0.0f};   // Zap, Flame, Siren, Clink
        for (int i = 0; i < 4; ++i) w[i] = std::fmax(0.0f, 1.0f - std::fabs(x - c[i]) / 0.6f);
    }

    void prepare(float sr)
    {
        sr_ = sr;
        dt_ = (float)kChunk / sr;
        onStep_ = dt_ / 0.05f;
        presIn_ = 1.0f - std::exp(-dt_ / 0.5f);
        presOut_ = 1.0f - std::exp(-dt_ / 1.5f);
        lvlC_ = 1.0f - std::exp(-dt_ / 0.02f);
        slowC_ = 1.0f - std::exp(-dt_ / 0.3f);
        sceneC_ = 1.0f - std::exp(-dt_ / 0.5f);   // ~1.5 s to settle
        tiltC_ = op(900.0f);
        aRum_ = op(110.0f); aWash_ = op(700.0f); aMur_ = op(1100.0f); aMurHp_ = op(250.0f); aCrowdLp_ = op(3200.0f);
        aWindLo_ = op(80.0f); aPlantRum_ = op(70.0f); aSteam_ = op(2500.0f); aFar_ = op(300.0f); aSizzle_ = op(3000.0f);
        aSiren_ = op(2500.0f); aEcho_ = op(2500.0f);
        burstDec_ = std::exp(-1.0f / (0.0005f * sr));
        snapDec_ = std::exp(-1.0f / (0.002f * sr));
        clackDec_ = std::exp(-1.0f / (0.004f * sr));
        flickC_ = 1.0f - std::exp(-1.0f / (0.002f * sr));
        svfSet(clackBp_, 1600.0f, 4.0f);
        svfSet(shimBp_, 5200.0f, 2.0f);
        svfSet(fanBpL_, 380.0f, 1.5f); svfSet(fanBpR_, 420.0f, 1.5f);
        // Street-canyon echo: 97 / 141 ms (lines a power of two long, allocated here, never in process()).
        echoDL_ = std::max(1, (int)std::lround(0.097f * sr));
        echoDR_ = std::max(1, (int)std::lround(0.141f * sr));
        int len = 1;
        while (len < echoDR_ + 2) len <<= 1;
        echoL_.assign((size_t)len, 0.0f); echoR_.assign((size_t)len, 0.0f);
        echoMask_ = len - 1;
        reset();
    }

    void reset()
    {
        on_ = onT ? 1.0f : 0.0f;
        pres_ = 0.0f;
        lvl_ = levelT; wid_ = widthT; tone_ = toneT; dist_ = distT;
        g0_ = g1_ = 0.0f;
        keyGen_ = -1; rootPc_ = -1; mul_ = 0.0f;
        clear();
    }

    // Control tick (32-sample grid). seed / k: the random source and the chunk index; drone: a note sounds
    // (gate or Hold); keyHz[128]: Hz of the key's notes (0 = not in the key), keyGen changes with it; rootPc:
    // Root (0 = C); mul: pitch factor (Black Hole redshift, a Parallel progression).
    void tick(uint32_t seed, int64_t k, bool drone, const float* keyHz, int keyGen, int rootPc, float mul)
    {
        on_ = onT ? std::fmin(1.0f, on_ + onStep_) : std::fmax(0.0f, on_ - onStep_);
        const float pt = drone ? 1.0f : 0.0f;
        pres_ += (drone ? presIn_ : presOut_) * (pt - pres_);
        if (std::fabs(pt - pres_) < 1.0e-4f) pres_ = pt;
        lvl_ += lvlC_ * (levelT - lvl_);
        if (std::fabs(levelT - lvl_) < 1.0e-5f) lvl_ = levelT;
        g0_ = g1_;
        g1_ = lvl_ * on_ * pres_;
        if (g1_ < 1.0e-6f) g1_ = 0.0f;
        if (g0_ == 0.0f && g1_ == 0.0f)
        {
            if (!clear_) clear();
            return;
        }
        clear_ = false;
        seed_ = seed; k_ = k;
        wid_ += lvlC_ * (widthT - wid_);
        tone_ += lvlC_ * (toneT - tone_);
        dist_ += slowC_ * (distT - dist_);
        if (std::fabs(distT - dist_) < 1.0e-5f) dist_ = distT;
        const bool spawn = drone && on_ > 0.0f && onT;

        // Pitches: the hum on the root (G1..F#2) x mul, the key notes for the events.
        keyHz_ = keyHz;
        if (keyGen != keyGen_ || rootPc != rootPc_ || mul != mul_)
        {
            keyGen_ = keyGen; rootPc_ = rootPc; mul_ = mul;
            const int n = 31 + ((rootPc - 31 % 12) % 12 + 12) % 12;
            const float hz = keyHz[n] > 0.0f ? keyHz[n] : 440.0f * std::exp2((float)(n - 69) / 12.0f);
            humT_ = std::log2(hz * mul);
            if (humL_ <= 0.0f) humL_ = humT_;
        }
        humL_ += (1.0f - std::exp(-dt_ / 0.3f)) * (humT_ - humL_);
        humHz_ = std::exp2(humL_);

        // Scene: each bed's gain glides to the scene's weight; a bed that reaches 0 is cleared and skipped.
        const int sc = std::min(std::max(scene, 0), kBeds - 1);
        for (int b = 0; b < kBeds; ++b)
        {
            const float t = kScene[sc][b];
            bg0_[b] = bg1_[b];
            bl_[b] += sceneC_ * (t - bl_[b]);
            if (std::fabs(t - bl_[b]) < 1.0e-4f) bl_[b] = t;
            bg1_[b] = bl_[b] * kBedGain[b];
            const bool run = bg0_[b] > 0.0f || bg1_[b] > 0.0f;
            if (!run && bedRun_[b]) bedClear(b);
            bedRun_[b] = run;
        }
        if (bedRun_[kTraffic]) tickTraffic(spawn);
        if (bedRun_[kCrowd]) tickCrowd(spawn);
        if (bedRun_[kWind]) tickWind();
        if (bedRun_[kHolo]) tickHolo();
        if (bedRun_[kPlant]) tickPlant(spawn);
        if (bedRun_[kNeon]) tickNeon(spawn);
        if (bedRun_[kRoof]) tickRoof();

        // Events.
        if (spawn && rate > 0.0f && u(100) < 0.6f * std::pow(rate, 1.6f) * dt_)
        {
            float w[4];
            mixWeights(mix, w);
            const float tot = w[0] + w[1] + w[2] + w[3];
            float r = u(101) * tot;
            int kind = 3;
            for (int i = 0; i < 4; ++i) { if (r < w[i]) { kind = i; break; } r -= w[i]; }
            startEvent(kind, mul);
        }
        evRun_ = false;
        for (auto& z : zap_) if (z.on) { tickZap(z); evRun_ = true; }
        if (fl_.on) { tickFlame(); evRun_ = true; }
        if (si_.on) { tickSiren(); evRun_ = true; }
        for (auto& c : ck_) if (c.on) { tickClink(c); evRun_ = true; }

        // Bus: Distance (two one-poles), level and width, the echo send.
        {
            const float d = dist_;
            dc_ = op(16000.0f * std::pow(1100.0f / 16000.0f, d));
            dg0_ = dg1_; dg1_ = 1.0f - 0.35f * d;
            es0_ = es1_; es1_ = 0.45f * d * std::sqrt(d);
            wd0_ = wd1_; wd1_ = wid_ * (1.0f - 0.5f * d);
            if (es1_ > 0.0f) echoTail_ = (int)(1.5f / dt_);
            else if (echoTail_ > 0 && --echoTail_ == 0)
            {
                std::fill(echoL_.begin(), echoL_.end(), 0.0f); std::fill(echoR_.begin(), echoR_.end(), 0.0f);
                echoLpL_ = echoLpR_ = 0.0f;
            }
        }
    }

    bool needsRun() const { return g0_ > 0.0f || g1_ > 0.0f; }

    // The chunk piece [from, from + n) at position phase inside its 32-sample chunk.
    void render(float* outL, float* outR, int from, int n, int phase)
    {
        const bool stereo = outR != outL;
        float bL[kChunk], bR[kChunk];
        for (int i = 0; i < n; ++i) bL[i] = bR[i] = 0.0f;
        if (bedRun_[kTraffic]) renderTraffic(bL, bR, n, phase);
        if (bedRun_[kCrowd]) renderCrowd(bL, bR, n, phase);
        if (bedRun_[kWind]) renderWind(bL, bR, n, phase);
        if (bedRun_[kHolo]) renderHolo(bL, bR, n, phase);
        if (bedRun_[kPlant]) renderPlant(bL, bR, n, phase);
        if (bedRun_[kNeon]) renderNeon(bL, bR, n, phase);
        if (bedRun_[kRoof]) renderRoof(bL, bR, n, phase);
        if (evRun_)
        {
            for (auto& z : zap_) if (z.on) renderZap(z, bL, bR, n, phase);
            if (fl_.on) renderFlame(bL, bR, n, phase);
            if (si_.on) renderSiren(bL, bR, n, phase);
            for (auto& c : ck_) if (c.on) renderClink(c, bL, bR, n, phase);
        }
        // Distance, echo, tone tilt, width, level; into the bus.
        constexpr float inv = 1.0f / (float)kChunk;
        const float a = dc_, tl = 2.0f * tone_;
        const float ddg = (dg1_ - dg0_) * inv, des = (es1_ - es0_) * inv, dw = (wd1_ - wd0_) * inv, dg = (g1_ - g0_) * inv;
        const bool echo = echoTail_ > 0;
        float l1 = dL1_, l2 = dL2_, r1 = dR1_, r2 = dR2_, zl = tlL_, zr = tlR_;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float)(phase + 1 + i);
            l1 += a * (bL[i] - l1); l2 += a * (l1 - l2);
            r1 += a * (bR[i] - r1); r2 += a * (r1 - r2);
            const float dgn = dg0_ + ddg * t;
            float l = l2 * dgn, r = r2 * dgn;
            if (echo)
            {
                // Crossed street-canyon echo: each line hears the other's (low-passed) output.
                const float es = es0_ + des * t;
                const float oL = echoL_[(size_t)((echoW_ - echoDL_) & echoMask_)], oR = echoR_[(size_t)((echoW_ - echoDR_) & echoMask_)];
                echoLpL_ += aEcho_ * (oL - echoLpL_); echoLpR_ += aEcho_ * (oR - echoLpR_);
                const float m = 0.5f * (l + r);
                echoL_[(size_t)echoW_] = m * es + 0.28f * echoLpR_;
                echoR_[(size_t)echoW_] = m * es + 0.28f * echoLpL_;
                echoW_ = (echoW_ + 1) & echoMask_;
                l += echoLpL_; r += echoLpR_;
            }
            zl += tiltC_ * (l - zl); zr += tiltC_ * (r - zr);
            l = zl + (l - zl) * tl; r = zr + (r - zr) * tl;
            const float g = g0_ + dg * t, w = wd0_ + dw * t;
            const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * w;
            if (stereo) { outL[from + i] += (m + sd) * g; outR[from + i] += (m - sd) * g; }
            else outL[from + i] += m * g;
        }
        dL1_ = mpc::dsp::flushDenormal(l1); dL2_ = mpc::dsp::flushDenormal(l2); dR1_ = mpc::dsp::flushDenormal(r1); dR2_ = mpc::dsp::flushDenormal(r2);
        tlL_ = mpc::dsp::flushDenormal(zl); tlR_ = mpc::dsp::flushDenormal(zr);
        echoLpL_ = mpc::dsp::flushDenormal(echoLpL_); echoLpR_ = mpc::dsp::flushDenormal(echoLpR_);
    }

private:
    struct Svf
    {
        float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f, s1 = 0.0f, s2 = 0.0f;
        inline float bp(float x)   // unity gain at the centre
        {
            const float v3 = x - s2;
            const float v1 = a1 * s1 + a2 * v3;
            const float v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
            return v1 * k;
        }
        void flush() { s1 = mpc::dsp::flushDenormal(s1); s2 = mpc::dsp::flushDenormal(s2); }
    };
    void svfSet(Svf& f, float hz, float q) const
    {
        const float g = std::tan(3.14159265f * std::fmin(hz, 0.45f * sr_) / sr_);
        f.k = 1.0f / q;
        f.a1 = 1.0f / (1.0f + g * (g + f.k)); f.a2 = g * f.a1; f.a3 = g * f.a2;
    }
    // A 4-lane state-variable band-pass (unity gain at each lane's centre).
    struct Svf4 { C4 a1, a2, a3, k, s1, s2; };
    void svf4Set(Svf4& f, const float* hz, const float* q) const
    {
        for (int j = 0; j < 4; ++j)
        {
            const float g = std::tan(3.14159265f * std::fmin(hz[j], 0.45f * sr_) / sr_), kk = 1.0f / q[j];
            const float a1 = 1.0f / (1.0f + g * (g + kk));
            f.k[j] = kk; f.a1[j] = a1; f.a2[j] = g * a1; f.a3[j] = g * g * a1;
        }
    }
    static inline C4 svf4Bp(Svf4& f, C4 x)
    {
        const C4 v3 = x - f.s2;
        const C4 v1 = f.a1 * f.s1 + f.a2 * v3;
        const C4 v2 = f.s2 + f.a2 * f.s1 + f.a3 * v3;
        f.s1 = 2.0f * v1 - f.s1; f.s2 = 2.0f * v2 - f.s2;
        return v1 * f.k;
    }
    static void flush4(C4& v) { for (int j = 0; j < 4; ++j) v[j] = mpc::dsp::flushDenormal(v[j]); }

    float op(float hz) const { return 1.0f - std::exp(-6.2831853f * std::fmin(hz, 0.45f * sr_) / sr_); }
    float u(int lane) const { return std::fmin(0.99999f, 0.5f * (EvoLanes::hashRnd(seed_, lane, k_) + 1.0f)); }
    static float pan(float p, bool right) { return std::sqrt(0.5f * (right ? 1.0f + p : 1.0f - p)) * 1.41421356f; }
    // A key note in [lo, hi] (MIDI), the u-th of them; 0 = none.
    float pick(int lo, int hi, float uu) const
    {
        if (!keyHz_) return 0.0f;
        lo = std::max(0, lo); hi = std::min(127, hi);
        int c[24], nc = 0;
        for (int m = lo; m <= hi && nc < 24; ++m) if (keyHz_[m] > 0.0f) c[nc++] = m;
        if (nc == 0) return 0.0f;
        return keyHz_[c[std::min(nc - 1, (int)(uu * (float)nc))]];
    }
    float ramp(float a0, float a1, int phase, int i) const { return a0 + (a1 - a0) * (float)(phase + 1 + i) * (1.0f / (float)kChunk); }
    // A slow random level 0..1 that holds for seg seconds (lane, offset), smoothed per chunk.
    float slowRnd(int lane, float seg) const
    {
        const int64_t s = (int64_t)std::floor((double)k_ * (double)dt_ / (double)seg);
        return 0.5f * (EvoLanes::hashRnd(seed_ ^ 0x43495459u, lane, s) + 1.0f);   // "CITY"
    }

    // ---- Traffic --------------------------------------------------------------------------------------------
    struct Car { bool on = false; float t = 0.0f, len = 4.0f, p0 = 0.0f, p1 = 0.0f, peak = 1.0f, bright = 0.5f, hz = 120.0f; };
    Car car_[4];
    C4 carZ_ = c4(0.0f), carPh_ = c4(0.0f), carInc0_ = c4(0.0f), carInc1_ = c4(0.0f), carA0_ = c4(0.0f), carA1_ = c4(0.0f);
    C4 carC_ = c4(0.0f), carGL_ = c4(0.0f), carGR_ = c4(0.0f);
    float rumL1_ = 0, rumL2_ = 0, rumR1_ = 0, rumR2_ = 0, washL_ = 0, washR_ = 0, sw0_ = 0, sw1_ = 0;
    mpc::dsp::Xorshift32 tRng_{0x54524146u};   // "TRAF"

    void tickTraffic(bool spawn)
    {
        sw0_ = sw1_;
        sw1_ += slowC_ * 0.2f * ((0.6f + 0.4f * slowRnd(1, 3.0f)) - sw1_);
        if (spawn && u(10) < 0.45f * dt_)
            for (int j = 0; j < 4; ++j)
                if (!car_[j].on)
                {
                    Car& c = car_[j];
                    c.on = true; c.t = 0.0f; c.len = 3.0f + 4.0f * u(11);
                    const float side = u(12) < 0.5f ? -1.0f : 1.0f;
                    c.p0 = -0.9f * side; c.p1 = 0.9f * side;
                    c.peak = 0.5f + 0.5f * u(13); c.bright = u(14);
                    c.hz = 90.0f + 260.0f * u(15);
                    carZ_[j] = 0.0f; carPh_[j] = 0.0f;
                    break;
                }
        for (int j = 0; j < 4; ++j)
        {
            Car& c = car_[j];
            carA0_[j] = carA1_[j]; carInc0_[j] = carInc1_[j];
            if (!c.on) { carA1_[j] = 0.0f; continue; }
            c.t += dt_;
            const float x = std::fmin(1.0f, c.t / c.len);
            const float s = Stars::sine(0.5f * x);   // 0 -> 1 -> 0 (half a sine)
            const float env = s * s;
            carA1_[j] = env * c.peak;
            carC_[j] = op(250.0f + 2800.0f * env * (0.3f + 0.7f * c.bright));
            const float p = c.p0 + (c.p1 - c.p0) * x;
            carGL_[j] = pan(p, false); carGR_[j] = pan(p, true);
            carInc1_[j] = std::fmin(c.hz * (1.03f - 0.06f * x) / sr_, 0.45f);
            if (carInc0_[j] <= 0.0f) carInc0_[j] = carInc1_[j];
            if (x >= 1.0f) c.on = false;
        }
    }
    void renderTraffic(float* bL, float* bR, int n, int phase)
    {
        const float g0 = bg0_[kTraffic], g1 = bg1_[kTraffic];
        const float ar = aRum_, aw = aWash_;
        constexpr float inv = 1.0f / (float)kChunk;
        const C4 dA = (carA1_ - carA0_) * inv, dI = (carInc1_ - carInc0_) * inv;
        C4 z = carZ_, ph = carPh_;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float)(phase + 1 + i);
            const float nl = tRng_.nextBipolar(), nr = tRng_.nextBipolar();
            rumL1_ += ar * (nl - rumL1_); rumL2_ += ar * (rumL1_ - rumL2_);
            rumR1_ += ar * (nr - rumR1_); rumR2_ += ar * (rumR1_ - rumR2_);
            washL_ += aw * (nl - washL_); washR_ += aw * (nr - washR_);
            const float sw = sw0_ + (sw1_ - sw0_) * t * inv;
            float l = rumL2_ * 3.0f + washL_ * 0.35f * sw, r = rumR2_ * 3.0f + washR_ * 0.35f * sw;
            // Passing cars (4 lanes): tyre noise and an electric whine through a low-pass that opens as they come.
            C4 nz;
            for (int j = 0; j < 4; ++j) nz[j] = tRng_.nextBipolar();
            ph = c4wrap(ph + carInc0_ + dI * t);
            const C4 tri = c4abs(ph * 4.0f - c4(2.0f)) - c4(1.0f);
            z = z + carC_ * (nz * 0.8f + tri * 0.3f - z);
            const C4 y = z * (carA0_ + dA * t);
            l += c4sum(y * carGL_) * 0.8f; r += c4sum(y * carGR_) * 0.8f;
            const float g = ramp(g0, g1, phase, i);
            bL[i] += l * g; bR[i] += r * g;
        }
        flush4(z);
        carZ_ = z; carPh_ = ph;
        rumL1_ = mpc::dsp::flushDenormal(rumL1_); rumL2_ = mpc::dsp::flushDenormal(rumL2_); rumR1_ = mpc::dsp::flushDenormal(rumR1_); rumR2_ = mpc::dsp::flushDenormal(rumR2_);
        washL_ = mpc::dsp::flushDenormal(washL_); washR_ = mpc::dsp::flushDenormal(washR_);
    }

    // ---- Crowd ----------------------------------------------------------------------------------------------
    struct Talker { bool talk = false; float left = 0.0f, syl = 0.0f, sylLen = 0.2f, amp = 0.0f, base = 160.0f, f1 = 500.0f, f2 = 1500.0f, t1 = 500.0f, t2 = 1500.0f; int n = 0; };
    Talker tk_[4];
    Svf4 fm1_{}, fm2_{};
    C4 tkPh_ = c4(0.0f), tkInc_ = c4(0.0f), tkA0_ = c4(0.0f), tkA1_ = c4(0.0f), tkGL_ = c4(0.0f), tkGR_ = c4(0.0f);
    float murHpL_ = 0, murHpR_ = 0, murLpL_ = 0, murLpR_ = 0, crowdL_ = 0, crowdR_ = 0, mu0_ = 0, mu1_ = 0;
    mpc::dsp::Xorshift32 cRng_{0x43524F57u};   // "CROW"

    void tickCrowd(bool spawn)
    {
        static constexpr float kVow[6][2] = {{730, 1090}, {530, 1840}, {300, 2250}, {570, 850}, {320, 900}, {500, 1500}};
        mu0_ = mu1_;
        mu1_ += slowC_ * 0.3f * ((0.5f + 0.5f * slowRnd(20, 2.5f)) - mu1_);
        float f1[4], f2[4], q1[4], q2[4];
        for (int j = 0; j < 4; ++j)
        {
            Talker& tk = tk_[j];
            const int L = 30 + 10 * j;
            tkA0_[j] = tkA1_[j];
            if (!tk.talk)
            {
                tk.left -= dt_;
                if (tk.left <= 0.0f && spawn)
                {
                    tk.talk = true; tk.left = 1.0f + 3.0f * u(L);
                    tk.base = (u(L + 1) < 0.5f ? 105.0f : 175.0f) * (0.85f + 0.3f * u(L + 2));
                    tk.syl = 0.0f; tk.n = 0;
                    const float p = 0.85f * (2.0f * u(L + 3) - 1.0f), v = 0.6f + 0.4f * u(L + 4);   // place, nearness
                    tkGL_[j] = pan(p, false) * v; tkGR_[j] = pan(p, true) * v;
                }
                tkA1_[j] = 0.0f;
            }
            else
            {
                tk.syl -= dt_;
                if (tk.syl <= 0.0f)
                {
                    tk.sylLen = 0.09f + 0.19f * u(L + 5);
                    tk.syl = tk.sylLen;
                    tk.amp = u(L + 6) < 0.18f ? 0.0f : 0.45f + 0.55f * u(L + 7);
                    const int v = std::min(5, (int)(6.0f * u(L + 8)));
                    tk.t1 = kVow[v][0] * (0.9f + 0.2f * u(L + 9)); tk.t2 = kVow[v][1];
                    ++tk.n;
                    tk.left -= tk.sylLen;
                    if (tk.left <= 0.0f) { tk.talk = false; tk.left = 0.5f + 2.5f * u(L + 3); tk.amp = 0.0f; }
                }
                const float x = 1.0f - tk.syl / tk.sylLen;
                tkA1_[j] = tk.amp * 4.0f * x * (1.0f - x);
                const float glide = 1.0f + 0.12f * (0.5f - std::fmin(1.0f, 0.12f * (float)tk.n)) + 0.05f * Stars::sine(0.5f * x);
                tkInc_[j] = std::fmin(tk.base * glide / sr_, 0.45f);
            }
            tk.f1 += 0.12f * (tk.t1 - tk.f1); tk.f2 += 0.12f * (tk.t2 - tk.f2);   // ~9 ms vowel glides
            f1[j] = tk.f1; f2[j] = tk.f2; q1[j] = 6.0f; q2[j] = 9.0f;
        }
        svf4Set(fm1_, f1, q1); svf4Set(fm2_, f2, q2);
    }
    void renderCrowd(float* bL, float* bR, int n, int phase)
    {
        const float g0 = bg0_[kCrowd], g1 = bg1_[kCrowd];
        constexpr float inv = 1.0f / (float)kChunk;
        const C4 dA = (tkA1_ - tkA0_) * inv;
        C4 ph = tkPh_;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float)(phase + 1 + i);
            const float nl = cRng_.nextBipolar(), nr = cRng_.nextBipolar();
            // Murmur: a band of noise 250 Hz .. 1.1 kHz that swells.
            murLpL_ += aMur_ * (nl - murLpL_); murLpR_ += aMur_ * (nr - murLpR_);
            murHpL_ += aMurHp_ * (murLpL_ - murHpL_); murHpR_ += aMurHp_ * (murLpR_ - murHpR_);
            const float mu = mu0_ + (mu1_ - mu0_) * t * inv;
            float l = (murLpL_ - murHpL_) * 0.9f * mu, r = (murLpR_ - murHpR_) * 0.9f * mu;
            // Talkers (4 lanes): a glottal saw with a breath, two formants.
            ph = c4wrap(ph + tkInc_);
            const C4 src = ph * 2.0f - c4(1.0f) + c4(0.25f * nl);
            const C4 y = (svf4Bp(fm1_, src) + svf4Bp(fm2_, src) * 0.6f) * (tkA0_ + dA * t);
            l += c4sum(y * tkGL_) * 0.5f; r += c4sum(y * tkGR_) * 0.5f;
            // A soft low-pass: voices in a street, never words.
            crowdL_ += aCrowdLp_ * (l - crowdL_); crowdR_ += aCrowdLp_ * (r - crowdR_);
            const float g = ramp(g0, g1, phase, i);
            bL[i] += crowdL_ * g; bR[i] += crowdR_ * g;
        }
        tkPh_ = ph;
        flush4(fm1_.s1); flush4(fm1_.s2); flush4(fm2_.s1); flush4(fm2_.s2);
        murHpL_ = mpc::dsp::flushDenormal(murHpL_); murHpR_ = mpc::dsp::flushDenormal(murHpR_); murLpL_ = mpc::dsp::flushDenormal(murLpL_); murLpR_ = mpc::dsp::flushDenormal(murLpR_);
        crowdL_ = mpc::dsp::flushDenormal(crowdL_); crowdR_ = mpc::dsp::flushDenormal(crowdR_);
    }

    // ---- Wind -----------------------------------------------------------------------------------------------
    Svf wBpL_, wBpR_, wWh_;
    float gu0_ = 0, gu1_ = 0, gv0_ = 0, gv1_ = 0, wh0_ = 0, wh1_ = 0, wLoL_ = 0, wLoR_ = 0, gustL_ = 0.3f, gustR_ = 0.3f;
    mpc::dsp::Xorshift32 wRng_{0x57494E44u};   // "WIND"

    void tickWind()
    {
        const float c = 1.0f - std::exp(-dt_ / 1.2f);
        gustL_ += c * (slowRnd(40, 2.3f) - gustL_);
        gustR_ += c * (slowRnd(41, 2.9f) - gustR_);
        gu0_ = gu1_; gv0_ = gv1_; wh0_ = wh1_;
        gu1_ = 0.25f + 0.75f * gustL_ * gustL_; gv1_ = 0.25f + 0.75f * gustR_ * gustR_;
        const float gm = 0.5f * (gustL_ + gustR_);
        wh1_ = std::fmax(0.0f, gm - 0.55f) * 2.2f;
        svfSet(wBpL_, 220.0f + 900.0f * gustL_, 1.3f);
        svfSet(wBpR_, 240.0f + 950.0f * gustR_, 1.3f);
        svfSet(wWh_, 650.0f + 800.0f * gm, 28.0f);
    }
    void renderWind(float* bL, float* bR, int n, int phase)
    {
        const float g0 = bg0_[kWind], g1 = bg1_[kWind], a = aWindLo_;
        for (int i = 0; i < n; ++i)
        {
            const float nl = wRng_.nextBipolar(), nr = wRng_.nextBipolar();
            const float gl = ramp(gu0_, gu1_, phase, i), gr = ramp(gv0_, gv1_, phase, i), wh = ramp(wh0_, wh1_, phase, i);
            wLoL_ += a * (nl - wLoL_); wLoR_ += a * (nr - wLoR_);
            const float w = wWh_.bp(0.5f * (nl + nr)) * wh * 0.8f;
            const float l = (wBpL_.bp(nl) * 1.2f + wLoL_ * 2.5f) * gl + w, r = (wBpR_.bp(nr) * 1.2f + wLoR_ * 2.5f) * gr + w;
            const float g = ramp(g0, g1, phase, i);
            bL[i] += l * g; bR[i] += r * g;
        }
        wBpL_.flush(); wBpR_.flush(); wWh_.flush();
        wLoL_ = mpc::dsp::flushDenormal(wLoL_); wLoR_ = mpc::dsp::flushDenormal(wLoR_);
    }

    // ---- Holo Hum -------------------------------------------------------------------------------------------
    Svf hScanL_, hScanR_, shimBp_;
    float hPhT_ = 0, hPhM_ = 0, hPhB_ = 0, hIncT_ = 0, hIncM_ = 0, hIncB_ = 0, hAm0_ = 0, hAm1_ = 0;
    mpc::dsp::Xorshift32 hRng_{0x484F4C4Fu};   // "HOLO"

    // A buzzing hum from one phase: harmonics 1..6 through the Chebyshev recurrence of cos.
    static inline float humWave(float ph)
    {
        float q = ph + 0.25f; if (q >= 1.0f) q -= 1.0f;
        const float c1 = Stars::sine(q), c2 = 2.0f * c1 * c1 - 1.0f, c3 = 2.0f * c1 * c2 - c1;
        const float c4v = 2.0f * c1 * c3 - c2, c5 = 2.0f * c1 * c4v - c3, c6 = 2.0f * c1 * c5 - c4v;
        return c1 + 0.55f * c2 + 0.4f * c3 + 0.28f * c4v + 0.16f * c5 + 0.12f * c6;
    }
    void tickHolo()
    {
        hIncT_ = std::fmin(humHz_ / sr_, 0.45f);
        hIncM_ = 50.0f / sr_;
        hIncB_ = std::fmin((humHz_ * 2.0f + 0.45f) / sr_, 0.45f);
        const double sw = (double)k_ * (double)dt_ / 7.0;
        const float s = 0.5f + 0.5f * Stars::sine((float)(sw - std::floor(sw)));
        svfSet(hScanL_, 300.0f * std::exp2(2.7f * s), 6.0f);
        svfSet(hScanR_, 300.0f * std::exp2(2.7f * (1.0f - s)), 6.0f);
        // Shimmer flicker: two fast wobbles (13 / 29 Hz) at the chunk rate, ramped.
        const double ta = (double)k_ * (double)dt_;
        const float f1 = Stars::sine((float)(ta * 13.0 - std::floor(ta * 13.0))), f2 = Stars::sine((float)(ta * 29.0 - std::floor(ta * 29.0)));
        hAm0_ = hAm1_;
        hAm1_ = std::fmax(0.0f, 0.5f + 0.3f * f1 + 0.2f * f2);
    }
    void renderHolo(float* bL, float* bR, int n, int phase)
    {
        const float g0 = bg0_[kHolo], g1 = bg1_[kHolo];
        const float tu = keyAmt, ma = 1.0f - keyAmt;
        for (int i = 0; i < n; ++i)
        {
            hPhT_ += hIncT_; if (hPhT_ >= 1.0f) hPhT_ -= 1.0f;
            hPhB_ += hIncB_; if (hPhB_ >= 1.0f) hPhB_ -= 1.0f;
            float hum = 0.0f;
            if (tu > 0.0f) hum += humWave(hPhT_) * tu;
            if (ma > 0.0f) { hPhM_ += hIncM_; if (hPhM_ >= 1.0f) hPhM_ -= 1.0f; hum += humWave(hPhM_) * ma; }
            hum += Stars::sine(hPhB_) * 0.35f;   // the slow beat with the second harmonic
            const float sh = shimBp_.bp(hRng_.nextBipolar()) * ramp(hAm0_, hAm1_, phase, i) * 0.6f;
            const float l = hum + hScanL_.bp(hum) * 2.0f + sh, r = hum + hScanR_.bp(hum) * 2.0f - sh;
            const float g = ramp(g0, g1, phase, i);
            bL[i] += l * g; bR[i] += r * g;
        }
        hScanL_.flush(); hScanR_.flush(); shimBp_.flush();
    }

    // ---- Plant ----------------------------------------------------------------------------------------------
    Svf clackBp_;
    float pRL1_ = 0, pRL2_ = 0, pRR1_ = 0, pRR2_ = 0, pMotPh_ = 0, pThPh_ = 0, pThI0_ = 0, pThI1_ = 0, pThA0_ = 0, pThA1_ = 0;
    float pClack_ = 0, stHpL_ = 0, stHpR_ = 0, st0_ = 0, st1_ = 0, pumpT_ = 0, pumpPer_ = 1.2f, steamT_ = 0, steamLen_ = 0;
    int pClackAt_ = -1;
    mpc::dsp::Xorshift32 pRng_{0x504C414Eu};   // "PLAN"

    void tickPlant(bool spawn)
    {
        // Pump: a thump every 0.9..1.4 s (period fixed by the seed), pitch 80 -> 45 Hz over 0.12 s.
        if (pumpT_ <= 0.0f) pumpPer_ = 0.9f + 0.5f * 0.5f * (EvoLanes::hashRnd(seed_ ^ 0x50554D50u, 0, 0) + 1.0f);
        pumpT_ += dt_;
        pClackAt_ = -1;
        if (pumpT_ >= pumpPer_) { pumpT_ -= pumpPer_; pThA1_ = 0.0f; pThPh_ = 0.0f; pClackAt_ = 0; }
        pThI0_ = pThI1_; pThA0_ = pThA1_;
        const float x = pumpT_;
        pThI1_ = (45.0f + 35.0f * std::exp(-x / 0.05f)) / sr_;
        pThA1_ = x < 0.004f ? x / 0.004f : std::exp(-(x - 0.004f) / 0.15f);
        if (pThI0_ <= 0.0f) pThI0_ = pThI1_;
        // Steam: a release every few seconds (0.5..2 s, 0.2 s in, 1 s out).
        st0_ = st1_;
        if (steamLen_ <= 0.0f && spawn && u(60) < 0.15f * dt_) { steamLen_ = 0.5f + 1.5f * u(61); steamT_ = 0.0f; }
        if (steamLen_ > 0.0f)
        {
            steamT_ += dt_;
            const float a = std::fmin(1.0f, steamT_ / 0.2f), rel = steamT_ > steamLen_ ? std::exp(-(steamT_ - steamLen_) / 0.35f) : 1.0f;
            st1_ = a * rel;
            if (steamT_ > steamLen_ + 2.0f) { steamLen_ = 0.0f; st1_ = 0.0f; }
        }
    }
    void renderPlant(float* bL, float* bR, int n, int phase)
    {
        const float g0 = bg0_[kPlant], g1 = bg1_[kPlant], ar = aPlantRum_, as = aSteam_;
        const float motInc = std::fmin(humHz_ / sr_, 0.45f);
        for (int i = 0; i < n; ++i)
        {
            const float nl = pRng_.nextBipolar(), nr = pRng_.nextBipolar();
            pRL1_ += ar * (nl - pRL1_); pRL2_ += ar * (pRL1_ - pRL2_);
            pRR1_ += ar * (nr - pRR1_); pRR2_ += ar * (pRR1_ - pRR2_);
            pMotPh_ += motInc; if (pMotPh_ >= 1.0f) pMotPh_ -= 1.0f;
            const float mot = (std::fabs(Stars::sine(pMotPh_)) - 0.6366f) * 0.25f;
            pThPh_ += ramp(pThI0_, pThI1_, phase, i); if (pThPh_ >= 1.0f) pThPh_ -= 1.0f;
            const float th = Stars::sine(pThPh_) * ramp(pThA0_, pThA1_, phase, i) * 0.9f;
            if (phase + i == pClackAt_) pClack_ = 1.0f;
            const float ck = clackBp_.bp(pClack_ * nl) * 0.6f;
            pClack_ *= clackDec_;
            if (pClack_ < 1.0e-6f) pClack_ = 0.0f;
            stHpL_ += as * (nl - stHpL_); stHpR_ += as * (nr - stHpR_);
            const float st = ramp(st0_, st1_, phase, i) * 0.22f;
            const float l = pRL2_ * 4.0f + mot + th + ck + (nl - stHpL_) * st, r = pRR2_ * 4.0f + mot + th + ck * 0.7f + (nr - stHpR_) * st;
            const float g = ramp(g0, g1, phase, i);
            bL[i] += l * g; bR[i] += r * g;
        }
        clackBp_.flush();
        pRL1_ = mpc::dsp::flushDenormal(pRL1_); pRL2_ = mpc::dsp::flushDenormal(pRL2_); pRR1_ = mpc::dsp::flushDenormal(pRR1_); pRR2_ = mpc::dsp::flushDenormal(pRR2_);
        stHpL_ = mpc::dsp::flushDenormal(stHpL_); stHpR_ = mpc::dsp::flushDenormal(stHpR_);
    }

    // ---- Neon Buzz ------------------------------------------------------------------------------------------
    float nPh_ = 0, nPhM_ = 0, nFl_ = 1, nFlT_ = 1, nFlLeft_ = 0, szL_ = 0, szR_ = 0;
    mpc::dsp::Xorshift32 nRng_{0x4E454F4Eu};   // "NEON"

    void tickNeon(bool spawn)
    {
        // Flicker: now and then (0.2 / s) a burst of dips, a new depth every chunk or two.
        if (nFlLeft_ <= 0.0f && spawn && u(70) < 0.2f * dt_) nFlLeft_ = 0.1f + 0.5f * u(71);
        if (nFlLeft_ > 0.0f)
        {
            nFlLeft_ -= dt_;
            if (u(72) < 0.6f) nFlT_ = 0.15f + 0.6f * u(73);
            if (nFlLeft_ <= 0.0f) nFlT_ = 1.0f;
        }
        else nFlT_ = 1.0f;
    }
    void renderNeon(float* bL, float* bR, int n, int phase)
    {
        const float g0 = bg0_[kNeon], g1 = bg1_[kNeon], a = aSizzle_;
        const float tu = keyAmt, ma = 1.0f - keyAmt;
        const float incT = std::fmin(humHz_ / sr_, 0.45f), incM = 50.0f / sr_;
        for (int i = 0; i < n; ++i)
        {
            nPh_ += incT; if (nPh_ >= 1.0f) nPh_ -= 1.0f;
            float s = Stars::sine(nPh_) * tu;
            if (ma > 0.0f) { nPhM_ += incM; if (nPhM_ >= 1.0f) nPhM_ -= 1.0f; s += Stars::sine(nPhM_) * ma; }
            const float rect = std::fabs(s), buzz = rect - 0.6366f;          // twice the hum, rich in harmonics
            const float r2 = rect * rect, ion = r2 * r2;                      // the sizzle rides on the peaks
            const float nl = nRng_.nextBipolar(), nr = nRng_.nextBipolar();
            szL_ += a * (nl - szL_); szR_ += a * (nr - szR_);
            nFl_ += flickC_ * (nFlT_ - nFl_);
            const float l = (buzz + (nl - szL_) * ion * 0.9f) * nFl_, r = (buzz * 0.9f + (nr - szR_) * ion * 0.9f) * nFl_;
            const float g = ramp(g0, g1, phase, i);
            bL[i] += l * g; bR[i] += r * g;
        }
        szL_ = mpc::dsp::flushDenormal(szL_); szR_ = mpc::dsp::flushDenormal(szR_);
    }

    // ---- Rooftop --------------------------------------------------------------------------------------------
    Svf fanBpL_, fanBpR_;
    float fL1_ = 0, fL2_ = 0, fR1_ = 0, fR2_ = 0, fb0_ = 0, fb1_ = 0, fanPh_ = 0;
    mpc::dsp::Xorshift32 rRng_{0x524F4F46u};   // "ROOF"

    void tickRoof()
    {
        const double ta = (double)k_ * (double)dt_ * 7.3;   // fan blades, 7.3 beats a second
        const float b = Stars::sine((float)(ta - std::floor(ta)));
        fb0_ = fb1_; fb1_ = 0.6f + 0.4f * b;
    }
    void renderRoof(float* bL, float* bR, int n, int phase)
    {
        const float g0 = bg0_[kRoof], g1 = bg1_[kRoof], a = aFar_;
        const float inc = std::fmin(2.0f * humHz_ / sr_, 0.45f);
        for (int i = 0; i < n; ++i)
        {
            const float nl = rRng_.nextBipolar(), nr = rRng_.nextBipolar();
            fL1_ += a * (nl - fL1_); fL2_ += a * (fL1_ - fL2_);
            fR1_ += a * (nr - fR1_); fR2_ += a * (fR1_ - fR2_);
            fanPh_ += inc; if (fanPh_ >= 1.0f) fanPh_ -= 1.0f;
            const float fb = ramp(fb0_, fb1_, phase, i);
            const float hum = (std::fabs(Stars::sine(fanPh_)) - 0.6366f) * 0.12f;
            const float l = fL2_ * 4.5f + (fanBpL_.bp(nl) * 0.5f + hum) * fb, r = fR2_ * 4.5f + (fanBpR_.bp(nr) * 0.5f + hum) * fb;
            const float g = ramp(g0, g1, phase, i);
            bL[i] += l * g; bR[i] += r * g;
        }
        fanBpL_.flush(); fanBpR_.flush();
        fL1_ = mpc::dsp::flushDenormal(fL1_); fL2_ = mpc::dsp::flushDenormal(fL2_); fR1_ = mpc::dsp::flushDenormal(fR1_); fR2_ = mpc::dsp::flushDenormal(fR2_);
    }

    // ---- Events ---------------------------------------------------------------------------------------------
    struct Zap
    {
        bool on = false;
        float t = 0, len = 0.3f, a0 = 0, a1 = 0, gate = 1, snap = 0, ph = 0, inc = 0, gL = 1, gR = 1;
        int snapAt = -1;
        Svf bp;
        mpc::dsp::Xorshift32 rng{0x5A415030u};
    };
    Zap zap_[2];
    struct Flame
    {
        bool on = false;
        float t = 0, len = 2.0f, atk = 0.3f, a0 = 0, a1 = 0, c = 0.1f, tb = 1, ph = 0, i0 = 0, i1 = 0, w0 = 0, w1 = 0, zl = 0, zr = 0, crl = 0, crr = 0;
        mpc::dsp::Xorshift32 rng{0x464C414Du};
    };
    Flame fl_;
    struct Siren
    {
        bool on = false, twoTone = false;
        float t = 0, len = 8.0f, lo = 600, hi = 900, period = 4.0f, ph = 0, i0 = 0, i1 = 0, a0 = 0, a1 = 0, p0 = 0, p1 = 0, zl = 0, zr = 0;
        float gL = 1, gR = 1;
    };
    Siren si_;
    struct Clink
    {
        bool on = false;
        float t = 0, e = 0, next = 0, gap = 0.25f, hitAmp = 1, gL = 1, gR = 1;
        int left = 0, at = -1;
        C4 y1 = c4(0.0f), y2 = c4(0.0f), b1 = c4(0.0f), b2 = c4(0.0f), in = c4(0.0f), w = c4(0.0f);
        mpc::dsp::Xorshift32 rng{0x434C4B30u};
    };
    Clink ck_[2];

    void startEvent(int kind, float mul)
    {
        if (kind == kZap)
        {
            Zap* z = !zap_[0].on ? &zap_[0] : (!zap_[1].on ? &zap_[1] : nullptr);
            if (!z) return;
            z->on = true; z->t = 0.0f; z->len = 0.1f + 0.5f * u(110); z->a1 = 0.0f; z->gate = 1.0f;
            z->snap = 0.0f; z->snapAt = 0;
            float hz = u(111) < keyAmt ? pick(43, 55, u(112)) : 0.0f;   // G2..G3
            if (hz <= 0.0f) hz = 120.0f;
            z->inc = std::fmin(hz * mul / sr_, 0.45f);
            svfSet(z->bp, 3000.0f + 3500.0f * u(113), 0.9f);
            const float p = 0.8f * (2.0f * u(114) - 1.0f);
            z->gL = pan(p, false); z->gR = pan(p, true);
        }
        else if (kind == kFlame)
        {
            if (fl_.on) return;
            fl_.on = true; fl_.t = 0.0f; fl_.len = 1.5f + 2.5f * u(120); fl_.atk = 0.15f + 0.25f * u(121); fl_.a1 = 0.0f;
            fl_.i1 = 55.0f / sr_; fl_.w1 = 0.0f;
        }
        else if (kind == kSiren)
        {
            if (si_.on) return;
            si_.on = true; si_.t = 0.0f; si_.len = 6.0f + 5.0f * u(130); si_.twoTone = u(131) < 0.45f;
            si_.period = si_.twoTone ? 1.3f + 0.3f * u(132) : 3.0f + 2.0f * u(132);
            const bool inKey = u(133) < keyAmt;
            float hi = inKey ? pick(74, 86, u(134)) : 0.0f;   // D5..D6
            if (hi <= 0.0f) hi = 900.0f;
            float lo = hi * (si_.twoTone ? 0.75f : 0.67f);    // a fourth (two-tone) / a fifth (wail) below
            if (inKey && keyHz_)
                for (int m = 86; m >= 50; --m)                // the key note at (or just under) it
                    if (keyHz_[m] > 0.0f && keyHz_[m] <= lo * 1.03f) { lo = keyHz_[m]; break; }
            si_.lo = lo * mul; si_.hi = hi * mul;
            si_.p0 = 0.9f * (2.0f * u(135) - 1.0f); si_.p1 = -0.6f * si_.p0;
            si_.a1 = 0.0f; si_.i1 = 0.0f;
        }
        else
        {
            Clink* c = !ck_[0].on ? &ck_[0] : (!ck_[1].on ? &ck_[1] : nullptr);
            if (!c) return;
            float f0 = u(140) < keyAmt ? pick(84, 96, u(141)) : 0.0f;   // C6..C7
            if (f0 <= 0.0f) f0 = 900.0f * std::exp2(1.4f * u(141));
            f0 *= mul;
            static constexpr float kRatio[4] = {1.0f, 2.756f, 5.404f, 8.933f};
            static constexpr float kT60[4] = {1.1f, 0.7f, 0.42f, 0.25f};
            static constexpr float kW[4] = {1.0f, 0.6f, 0.38f, 0.22f};
            const float size = 0.6f + 0.8f * u(142);
            for (int j = 0; j < 4; ++j)
            {
                const float f = f0 * kRatio[j];
                const bool ok = f < 0.42f * sr_;
                const float w = 6.2831853f * std::fmin(f, 0.42f * sr_) / sr_;
                const float r = std::exp(-6.9078f / (kT60[j] * size * sr_));
                c->b1[j] = 2.0f * r * std::cos(w); c->b2[j] = r * r;
                c->in[j] = ok ? (1.0f - r) * 2.0f * std::sin(w) : 0.0f;
                c->w[j] = ok ? kW[j] : 0.0f;
                c->y1[j] = 0.0f; c->y2[j] = 0.0f;
            }
            c->on = true; c->t = 0.0f; c->e = 0.0f; c->at = 0; c->hitAmp = 0.6f + 0.4f * u(143);
            c->left = u(144) < 0.35f ? 2 + (int)(3.0f * u(145)) : 0;   // a dropped bolt: 3..5 hits
            c->gap = 0.22f + 0.1f * u(146); c->next = c->gap;
            const float p = 0.8f * (2.0f * u(147) - 1.0f);
            c->gL = pan(p, false); c->gR = pan(p, true);
        }
    }

    void tickZap(Zap& z)
    {
        z.t += dt_;
        z.a0 = z.a1;
        if (u(115) < 0.5f) z.gate = u(116) < 0.25f ? 0.1f : 0.5f + 0.5f * u(117);   // the arc stutters
        const float x = z.t / z.len;
        z.a1 = x >= 1.0f ? 0.0f : z.gate * std::fmin(1.0f, z.t / 0.004f) * (1.0f - 0.5f * x);
        if (z.snapAt >= 0 && z.t > dt_) z.snapAt = -1;
        if (x >= 1.0f && z.a0 == 0.0f) z.on = false;
    }
    void renderZap(Zap& z, float* bL, float* bR, int n, int phase)
    {
        for (int i = 0; i < n; ++i)
        {
            if (phase + i == z.snapAt) z.snap = 1.0f;
            const float nz = z.rng.nextBipolar();
            z.ph += z.inc; if (z.ph >= 1.0f) z.ph -= 1.0f;
            float bz = std::fabs(Stars::sine(z.ph)) * 3.0f - 1.9f;            // a rectified, clipped buzz
            bz = bz > 1.0f ? 1.0f : (bz < -1.0f ? -1.0f : bz);
            const float a = ramp(z.a0, z.a1, phase, i);
            const float y = (z.bp.bp(nz) * 1.6f + bz * 0.35f) * a + nz * z.snap;
            z.snap *= snapDec_;
            if (z.snap < 1.0e-6f) z.snap = 0.0f;
            bL[i] += y * z.gL * kZapGain; bR[i] += y * z.gR * kZapGain;
        }
        z.bp.flush();
    }

    void tickFlame()
    {
        Flame& f = fl_;
        f.t += dt_;
        f.a0 = f.a1; f.i0 = f.i1; f.w0 = f.w1;
        const float env = f.t < f.atk ? f.t / f.atk : (f.t < f.len ? 1.0f : std::exp(-(f.t - f.len) / 0.6f));
        // Turbulence: a new random roughness 8..14 times a second.
        if (u(122) < 11.0f * dt_) f.tb = 0.55f + 0.45f * u(123);
        f.a1 = env * f.tb;
        f.c = op(220.0f + 1500.0f * env * f.tb);
        f.i1 = (35.0f + 25.0f * std::exp(-f.t / 0.2f)) / sr_;
        f.w1 = f.t < 0.6f ? std::fmin(1.0f, f.t / 0.03f) * std::exp(-f.t / 0.25f) : 0.0f;
        if (f.t > f.len + 2.0f) f.on = false;   // the tail is 30 dB down
    }
    void renderFlame(float* bL, float* bR, int n, int phase)
    {
        Flame& f = fl_;
        const float c = f.c;
        for (int i = 0; i < n; ++i)
        {
            const float a = ramp(f.a0, f.a1, phase, i);
            const float nl = f.rng.nextBipolar(), nr = f.rng.nextBipolar();
            f.zl += c * (nl - f.zl); f.zr += c * (nr - f.zr);
            f.ph += ramp(f.i0, f.i1, phase, i); if (f.ph >= 1.0f) f.ph -= 1.0f;
            const float wh = Stars::sine(f.ph) * ramp(f.w0, f.w1, phase, i) * 0.8f;
            if (f.rng.next() < (uint32_t)(a * 0.0025f * 4294967295.0f))
            {
                const float s = (f.rng.next() & 1u) ? 1.0f : -1.0f, p = f.rng.nextFloat();
                f.crl += s * 0.5f * (1.0f - p); f.crr += s * 0.5f * p;
            }
            const float l = (f.zl * 2.2f * a + wh + f.crl) * kFlameGain, r = (f.zr * 2.2f * a + wh + f.crr) * kFlameGain;
            f.crl *= 0.6f; f.crr *= 0.6f;
            bL[i] += l; bR[i] += r;
        }
        f.zl = mpc::dsp::flushDenormal(f.zl); f.zr = mpc::dsp::flushDenormal(f.zr); f.crl = mpc::dsp::flushDenormal(f.crl); f.crr = mpc::dsp::flushDenormal(f.crr);
    }

    void tickSiren()
    {
        Siren& s = si_;
        s.t += dt_;
        s.a0 = s.a1; s.i0 = s.i1;
        const float x = s.t / s.len;
        // Passing behind the blocks: swells in, out (a raised sine), a small Doppler drop.
        const float sw = x >= 1.0f ? 0.0f : Stars::sine(0.5f * x);
        s.a1 = sw * sw * (0.75f + 0.25f * slowRnd(80, 0.7f));
        float f;
        const float ph = s.t / s.period - std::floor(s.t / s.period);
        if (s.twoTone) f = ph < 0.5f ? s.hi : s.lo;
        else { const float w = 0.5f - 0.5f * Stars::sine(ph + 0.25f >= 1.0f ? ph - 0.75f : ph + 0.25f); f = s.lo * std::pow(s.hi / s.lo, w); }
        f *= 1.012f - 0.024f * std::fmin(1.0f, x);
        s.i1 = std::fmin(f / sr_, 0.45f);
        if (s.i0 <= 0.0f) s.i0 = s.i1;
        const float p = s.p0 + (s.p1 - s.p0) * std::fmin(1.0f, x);
        s.gL = pan(p, false); s.gR = pan(p, true);
        if (x >= 1.0f && s.a0 == 0.0f) s.on = false;
    }
    void renderSiren(float* bL, float* bR, int n, int phase)
    {
        Siren& s = si_;
        const float a = aSiren_;
        for (int i = 0; i < n; ++i)
        {
            s.ph += ramp(s.i0, s.i1, phase, i); if (s.ph >= 1.0f) s.ph -= 1.0f;
            float q = s.ph + 0.25f; if (q >= 1.0f) q -= 1.0f;
            const float c1 = Stars::sine(q), c2 = 2.0f * c1 * c1 - 1.0f, c3 = 2.0f * c1 * c2 - c1;
            const float y = (c1 + 0.35f * c2 + 0.2f * c3) * ramp(s.a0, s.a1, phase, i);
            s.zl += a * (y * s.gL - s.zl); s.zr += a * (y * s.gR - s.zr);
            bL[i] += s.zl * kSirenGain * 4.0f; bR[i] += s.zr * kSirenGain * 4.0f;
        }
        s.zl = mpc::dsp::flushDenormal(s.zl); s.zr = mpc::dsp::flushDenormal(s.zr);
    }

    void tickClink(Clink& c)
    {
        c.t += dt_;
        if (c.at >= 0 && c.t > dt_) c.at = -1;
        if (c.left > 0 && c.t >= c.next)
        {
            c.at = 0; c.hitAmp *= 0.62f; --c.left;
            c.gap *= 0.65f; c.next = c.t + c.gap;
        }
        if (c.left == 0 && c.t > c.next + 2.5f) c.on = false;
    }
    void renderClink(Clink& c, float* bL, float* bR, int n, int phase)
    {
        C4 y1 = c.y1, y2 = c.y2;
        for (int i = 0; i < n; ++i)
        {
            if (phase + i == c.at) c.e = c.hitAmp;
            const float x = c.e * c.rng.nextBipolar();
            c.e *= burstDec_;
            if (c.e < 1.0e-6f) c.e = 0.0f;
            const C4 y = c.b1 * y1 - c.b2 * y2 + c.in * x;
            y2 = y1; y1 = y;
            const float m = c4sum(y * c.w) * kClinkGain * 12.0f;
            bL[i] += m * c.gL; bR[i] += m * c.gR;
        }
        flush4(y1); flush4(y2);
        c.y1 = y1; c.y2 = y2;
    }

    // ---- clearing -------------------------------------------------------------------------------------------
    void bedClear(int b)
    {
        switch (b)
        {
            case kTraffic:
                for (auto& c : car_) c = Car();
                carZ_ = carPh_ = carInc0_ = carInc1_ = carA0_ = carA1_ = c4(0.0f);
                rumL1_ = rumL2_ = rumR1_ = rumR2_ = washL_ = washR_ = 0.0f; sw0_ = sw1_ = 0.0f;
                tRng_.reseed(0x54524146u);
                break;
            case kCrowd:
                for (int j = 0; j < 4; ++j) { tk_[j] = Talker(); tk_[j].left = 0.4f * (float)j; }   // they start one by one
                fm1_.s1 = fm1_.s2 = fm2_.s1 = fm2_.s2 = c4(0.0f);
                tkPh_ = tkInc_ = tkA0_ = tkA1_ = c4(0.0f);
                murHpL_ = murHpR_ = murLpL_ = murLpR_ = crowdL_ = crowdR_ = 0.0f; mu0_ = mu1_ = 0.0f;
                cRng_.reseed(0x43524F57u);
                break;
            case kWind:
                wBpL_.s1 = wBpL_.s2 = wBpR_.s1 = wBpR_.s2 = wWh_.s1 = wWh_.s2 = 0.0f;
                gu0_ = gu1_ = gv0_ = gv1_ = wh0_ = wh1_ = 0.0f; wLoL_ = wLoR_ = 0.0f; gustL_ = gustR_ = 0.3f;
                wRng_.reseed(0x57494E44u);
                break;
            case kHolo:
                hScanL_.s1 = hScanL_.s2 = hScanR_.s1 = hScanR_.s2 = shimBp_.s1 = shimBp_.s2 = 0.0f;
                hPhT_ = hPhM_ = hPhB_ = 0.0f; hAm0_ = hAm1_ = 0.0f;
                hRng_.reseed(0x484F4C4Fu);
                break;
            case kPlant:
                clackBp_.s1 = clackBp_.s2 = 0.0f;
                pRL1_ = pRL2_ = pRR1_ = pRR2_ = pMotPh_ = pThPh_ = pThI0_ = pThI1_ = pThA0_ = pThA1_ = 0.0f;
                pClack_ = 0.0f; pClackAt_ = -1; stHpL_ = stHpR_ = st0_ = st1_ = 0.0f;
                pumpT_ = 0.0f; steamT_ = steamLen_ = 0.0f;
                pRng_.reseed(0x504C414Eu);
                break;
            case kNeon:
                nPh_ = nPhM_ = 0.0f; nFl_ = nFlT_ = 1.0f; nFlLeft_ = 0.0f; szL_ = szR_ = 0.0f;
                nRng_.reseed(0x4E454F4Eu);
                break;
            default:
                fanBpL_.s1 = fanBpL_.s2 = fanBpR_.s1 = fanBpR_.s2 = 0.0f;
                fL1_ = fL2_ = fR1_ = fR2_ = fb0_ = fb1_ = fanPh_ = 0.0f;
                rRng_.reseed(0x524F4F46u);
                break;
        }
    }

    void clear()
    {
        clear_ = true;
        for (int b = 0; b < kBeds; ++b) { bedClear(b); bedRun_[b] = false; bg0_[b] = bg1_[b] = 0.0f; bl_[b] = 0.0f; }
        for (auto& z : zap_) { z = Zap(); }
        zap_[1].rng.reseed(0x5A415031u);
        fl_ = Flame(); si_ = Siren();
        for (auto& c : ck_) c = Clink();
        ck_[1].rng.reseed(0x434C4B31u);
        evRun_ = false;
        dL1_ = dL2_ = dR1_ = dR2_ = tlL_ = tlR_ = 0.0f;
        dg0_ = dg1_ = es0_ = es1_ = wd0_ = wd1_ = 0.0f;
        if (!echoL_.empty()) { std::fill(echoL_.begin(), echoL_.end(), 0.0f); std::fill(echoR_.begin(), echoR_.end(), 0.0f); }
        echoW_ = 0; echoTail_ = 0; echoLpL_ = echoLpR_ = 0.0f;
        humL_ = 0.0f; humT_ = 0.0f; humHz_ = 55.0f;
        keyGen_ = -1;
    }

    float sr_ = 48000.0f, dt_ = 32.0f / 48000.0f;
    float onStep_ = 0.0f, presIn_ = 0.1f, presOut_ = 0.02f, lvlC_ = 0.03f, slowC_ = 0.01f, sceneC_ = 0.01f;
    float on_ = 0.0f, pres_ = 0.0f, lvl_ = 0.7f, wid_ = 0.7f, tone_ = 0.5f, dist_ = 0.4f;
    float g0_ = 0.0f, g1_ = 0.0f;
    bool clear_ = true, evRun_ = false;
    int keyGen_ = -1, rootPc_ = -1;
    float mul_ = 0.0f;
    uint32_t seed_ = 0;
    int64_t k_ = 0;
    const float* keyHz_ = nullptr;
    float humL_ = 0.0f, humT_ = 0.0f, humHz_ = 55.0f;
    bool bedRun_[kBeds] = {};
    float bg0_[kBeds] = {}, bg1_[kBeds] = {}, bl_[kBeds] = {};
    // filter coefficients (prepare)
    float tiltC_ = 0.1f, aRum_ = 0, aWash_ = 0, aMur_ = 0, aMurHp_ = 0, aCrowdLp_ = 0, aWindLo_ = 0, aPlantRum_ = 0, aSteam_ = 0;
    float aFar_ = 0, aSizzle_ = 0, aSiren_ = 0, aEcho_ = 0, burstDec_ = 0.9f, snapDec_ = 0.9f, clackDec_ = 0.9f, flickC_ = 0.5f;
    // bus
    float dc_ = 1.0f, dg0_ = 0, dg1_ = 0, es0_ = 0, es1_ = 0, wd0_ = 0, wd1_ = 0;
    float dL1_ = 0, dL2_ = 0, dR1_ = 0, dR2_ = 0, tlL_ = 0, tlR_ = 0;
    std::vector<float> echoL_, echoR_;
    int echoW_ = 0, echoMask_ = 0, echoDL_ = 1, echoDR_ = 1, echoTail_ = 0;
    float echoLpL_ = 0.0f, echoLpR_ = 0.0f;
};

} // namespace nebula
