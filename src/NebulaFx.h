// NebulaFx.h - Nebula's own DSP building blocks (oscillator morph, ensemble, delay, oversampled
// tape, output limiter). Original code by KD for Nebula. The shimmer reverb is in NebulaReverb.h
// (1.82); its algorithms are listed here with the others.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Everything here sits on top of the SDK's framework/dsp blocks (DelayLine, OnePole,
// math helpers). Allocation happens only in prepare(); process functions are realtime safe.
//
// Algorithms (all textbook, implemented from scratch, no third-party code):
//   - PolyBLEP band-limited steps (Valimaki/Huovilainen, public technique)
//   - Ensemble: 3-tap modulated delay chorus (classic BBD ensemble idea)
//   - Reverb: 8-line feedback delay network with Householder matrix (Jot 1991, Stautner &
//     Puckette 1982) after Schroeder allpass diffusers (Schroeder 1962)
//   - Shimmer: two-head delay-line pitch shifter (+12 st) in the reverb feedback path
//   - 1.8 Lush mode: all 8 FDN lines modulated at different slow rates (incremental phase +
//     polynomial sine), one short Schroeder allpass inside each line, and a 4-head shimmer
//     pitch shifter with deterministic jittered 61-89 ms windows (weighted overlap-add) behind
//     a pre-shift low-pass; interval +12 / +7 / +19 / -12 st. Classic = the 1.7 code untouched.
//   - 1.9 TapeHi: 2x oversampled tape saturation, polyphase halfband FIR (Kaiser-windowed sinc,
//     designed in prepare()).
//   - 1.32 (Nebula): the Classic two-head shifter at any interval (its sweep speed), Shim Blend
//     (a second shifter a fifth above the interval), Reverse (two long backwards-reading heads)
//     and Swell (the reverb input and the shimmer duck at a note and rise again), all through
//     setShimmerExt() / swellTrigger(); never called (Nebula FX) = the 1.31 code path.
//   - 1.66 (Nebula): Ensemble::setVintage() (0.55 Hz sweep, 6 Hz deeper flutter, 7 kHz wet roll-off),
//     StereoDelay::setExt() (Ping-Pong with L / R times 2 : 3, saturation in the feedback path) and
//     ShimmerReverb::setVast() (Rev Mode Vast: 2.4x longer FDN lines, a longer decay, deeper line
//     modulation and a second in-loop allpass per line). Never called (Nebula FX) = the 1.65 code paths,
//     the same buffers (prepare()'s new arguments default to the old sizes).

#ifndef NEBULA_FX_H
#define NEBULA_FX_H

#include "dsp/math.h"
#include "dsp/delay_line.h"
#include "dsp/onepole.h"
#include "dsp/oscillator.h"
#include "dsp/noise.h"
#include "NebulaRunLine.h"
#include "NebulaSimd.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace nebula {

using namespace mpc::dsp;

// Soft ceiling for feedback paths: exactly linear below lim/2, then a smooth knee
// (continuous value and slope) that approaches but never exceeds `lim`.
inline float fbLimit(float x, float lim)
{
    const float a = std::fabs(x), t = 0.5f * lim;
    if (a <= t) return x;
    const float e = a - t, room = lim - t;
    const float y = t + e / (1.0f + e / room);
    return x < 0.0f ? -y : y;
}

// 1.12.2: cache key test for "same input, same result" (bitwise: +0 and -0 differ, as they may
// in a result).
inline bool sameBits(float a, float b)
{
    uint32_t x, y;
    std::memcpy(&x, &a, 4); std::memcpy(&y, &b, 4);
    return x == y;
}

// Sine of 2*pi*p for p in [0, 2) without floor(): parabola + one refinement (~0.1 % error).
inline float sin01(float p)
{
    if (p >= 1.0f) p -= 1.0f;
    const float x = 1.0f - 2.0f * p;                  // 1..-1
    float y = 4.0f * x * (1.0f - std::fabs(x));
    y = 0.225f * (y * std::fabs(y) - y) + y;
    return y;
}

// 1.65 Sub Shape Parabola: sin01() without its refinement step, the raw parabola 4x(1 - |x|): a sine-like wave
// with a little odd-harmonic edge (3rd harmonic about -28 dB), the rounder, buzzier sub of an old synth.
inline float par01(float p)
{
    if (p >= 1.0f) p -= 1.0f;
    const float x = 1.0f - 2.0f * p;
    return 4.0f * x * (1.0f - std::fabs(x));
}

// ---------------------------------------------------------------------------
// MorphOsc: one phase, four phase-aligned shapes (sine, triangle, saw, square),
// crossfaded continuously. pos in [0,4): 0 sine, 1 tri, 2 saw, 3 square, 4 -> sine.
// ---------------------------------------------------------------------------
class MorphOsc
{
public:
    void setInc(float inc) { inc_ = clamp(inc, 0.0f, 0.45f); }
    void setPhase(float p) { phase_ = wrapPhase(p); }

    float process(int w0, float frac)
    {
        const float t = phase_;
        float y = shape(w0, t);
        if (frac > 0.001f) y += frac * (shape((w0 + 1) & 3, t) - y);
        phase_ += inc_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        return y;
    }

    // 1.12.2: n (<= kMaxRender) samples at once, bit-identical to n calls of process(w0, frac).
    // The phases advance first (the same sequential adds), then each shape runs in a branch-free
    // loop the compiler can vectorise (same expressions as shape()); the PolyBLEP samples next
    // to a step (blep() != 0, a few per period) are then recomputed with the original
    // expression. Away from a step blep() is exactly 0.0f and x - 0.0f == x, so the result is
    // the same bit for bit.
    static constexpr int kMaxRender = 32;
    void render(int w0, float frac, float* y, int n)
    {
        float t[kMaxRender];
        for (int i = 0; i < n; ++i)
        {
            t[i] = phase_;
            phase_ += inc_;
            if (phase_ >= 1.0f) phase_ -= 1.0f;
        }
        renderFrom(w0, frac, t, y, n);
    }
    // The shape half of render(): t = the phases advance() stored for this oscillator.
    void renderFrom(int w0, float frac, const float* t, float* y, int n) const
    {
        shapes(w0, t, y, n);
        if (frac > 0.001f)
        {
            float s1[kMaxRender];
            shapes((w0 + 1) & 3, t, s1, n);
            NEBULA_VEC for (int i = 0; i < n; ++i) y[i] += frac * (s1[i] - y[i]);
        }
    }
    // The phase half of render() for m oscillators at once: osc j's phases go to
    // t[j * kMaxRender + i]. Each oscillator does exactly the adds of process(); four run side by
    // side so an in-order core (Cortex-A55) overlaps their add -> compare -> wrap chains.
    // 1.22.2: on arm64 (NEON) four oscillators share one vector register (same adds, compares
    // and subtracts per lane: bit-identical); arm32 keeps the scalar chains below.
    static void advance(MorphOsc* const* o, int m, float* t, int n)
    {
#if NEBULA_SIMD
        constexpr int kMax = 32;
        float* ph[kMax]; float inc[kMax]; float* out[kMax];
        for (int j0 = 0; j0 < m; j0 += kMax)
        {
            const int k = m - j0 < kMax ? m - j0 : kMax;
            for (int q = 0; q < k; ++q) { ph[q] = &o[j0 + q]->phase_; inc[q] = o[j0 + q]->inc_; out[q] = t + (j0 + q) * kMaxRender; }
            phaseRun(ph, inc, out, k, n);
        }
#else
        int j = 0;
        for (; j + 4 <= m; j += 4)
        {
            float p0 = o[j]->phase_, p1 = o[j + 1]->phase_, p2 = o[j + 2]->phase_, p3 = o[j + 3]->phase_;
            const float d0 = o[j]->inc_, d1 = o[j + 1]->inc_, d2 = o[j + 2]->inc_, d3 = o[j + 3]->inc_;
            float* t0 = t + j * kMaxRender; float* t1 = t0 + kMaxRender; float* t2 = t1 + kMaxRender; float* t3 = t2 + kMaxRender;
            for (int i = 0; i < n; ++i)
            {
                t0[i] = p0; t1[i] = p1; t2[i] = p2; t3[i] = p3;
                p0 += d0; p1 += d1; p2 += d2; p3 += d3;
                if (p0 >= 1.0f) p0 -= 1.0f;
                if (p1 >= 1.0f) p1 -= 1.0f;
                if (p2 >= 1.0f) p2 -= 1.0f;
                if (p3 >= 1.0f) p3 -= 1.0f;
            }
            o[j]->phase_ = p0; o[j + 1]->phase_ = p1; o[j + 2]->phase_ = p2; o[j + 3]->phase_ = p3;
        }
        for (; j + 2 <= m; j += 2)
        {
            float p0 = o[j]->phase_, p1 = o[j + 1]->phase_;
            const float d0 = o[j]->inc_, d1 = o[j + 1]->inc_;
            float* t0 = t + j * kMaxRender; float* t1 = t0 + kMaxRender;
            for (int i = 0; i < n; ++i)
            {
                t0[i] = p0; t1[i] = p1;
                p0 += d0; p1 += d1;
                if (p0 >= 1.0f) p0 -= 1.0f;
                if (p1 >= 1.0f) p1 -= 1.0f;
            }
            o[j]->phase_ = p0; o[j + 1]->phase_ = p1;
        }
        for (; j < m; ++j)
        {
            float p = o[j]->phase_;
            const float d = o[j]->inc_;
            float* t0 = t + j * kMaxRender;
            for (int i = 0; i < n; ++i) { t0[i] = p; p += d; if (p >= 1.0f) p -= 1.0f; }
            o[j]->phase_ = p;
        }
#endif
    }

private:
    void shapes(int w, const float* t, float* y, int n) const
    {
        const float dt = inc_, hi = 1.0f - dt;   // blep()'s step zones: t < dt, t > 1 - dt
        switch (w)
        {
            case 0:
                NEBULA_VEC for (int i = 0; i < n; ++i) y[i] = sin01(t[i]);
                break;
            case 1:
                NEBULA_VEC for (int i = 0; i < n; ++i)
                {
                    const float x = t[i];
                    y[i] = x < 0.25f ? 4.0f * x : (x < 0.75f ? 2.0f - 4.0f * x : 4.0f * x - 4.0f);
                }
                break;
            case 2:
            {
                int edge = 0;                        // any sample next to the step in this run?
                NEBULA_VEC for (int i = 0; i < n; ++i)
                {
                    float u = t[i] + 0.5f; if (u >= 1.0f) u -= 1.0f;
                    y[i] = 2.0f * u - 1.0f;
                    edge |= (int)(u < dt) | (int)(u > hi);
                }
                if (edge)
                    for (int i = 0; i < n; ++i)
                    {
                        float u = t[i] + 0.5f; if (u >= 1.0f) u -= 1.0f;
                        if (u < dt || u > hi) y[i] = 2.0f * u - 1.0f - blep(u, inc_);
                    }
                break;
            }
            default:
            {
                int edge = 0;
                NEBULA_VEC for (int i = 0; i < n; ++i)
                {
                    const float x = t[i];
                    float u = x + 0.5f; if (u >= 1.0f) u -= 1.0f;
                    y[i] = x < 0.5f ? 1.0f : -1.0f;
                    edge |= (int)(x < dt) | (int)(x > hi) | (int)(u < dt) | (int)(u > hi);
                }
                if (edge)
                    for (int i = 0; i < n; ++i)
                    {
                        const float x = t[i];
                        float u = x + 0.5f; if (u >= 1.0f) u -= 1.0f;
                        if (x < dt || x > hi || u < dt || u > hi)
                            y[i] = (x < 0.5f ? 1.0f : -1.0f) + blep(x, inc_) - blep(u, inc_);
                    }
                break;
            }
        }
    }

    static float blep(float t, float dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    float shape(int w, float t) const
    {
        switch (w)
        {
            case 0: return sin01(t);
            case 1: return t < 0.25f ? 4.0f * t : (t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f);
            case 2:
            {
                float u = t + 0.5f; if (u >= 1.0f) u -= 1.0f;          // zero-crossing aligned saw
                return 2.0f * u - 1.0f - blep(u, inc_);
            }
            default:
            {
                float u = t + 0.5f; if (u >= 1.0f) u -= 1.0f;
                return (t < 0.5f ? 1.0f : -1.0f) + blep(t, inc_) - blep(u, inc_);
            }
        }
    }
    float phase_ = 0.0f, inc_ = 0.01f;
};

// ---------------------------------------------------------------------------
// Ensemble: 3 modulated taps per channel, slow + fast (flutter) modulation.
// 1.82 (CPU, the same output bit for bit): in runs of up to kRunMax samples. The taps move every 8 samples, so they
// read 8 samples in a row; with the mix at 0 they are not read at all.
// ---------------------------------------------------------------------------
class Ensemble
{
public:
    void prepare(double sr)
    {
        sr_ = (float)sr;
        for (auto& d : dl_) d.prepare((int)(0.03 * sr) + 4);
        slowInc_ = 0.45f / sr_; fastInc_ = 5.3f / sr_;
        // 1.66 Vintage (Nebula Ens Mode): 0.55 Hz sweep, 6 Hz flutter; the blend moves in 50 ms (per 8-sample step).
        vSlowInc_ = 0.55f / sr_; vFastInc_ = 6.0f / sr_;
        vinStep_ = 8.0f / (0.05f * sr_);
        vLpA_ = 1.0f - std::exp(-kTwoPi * 7000.0f / sr_);
    }
    void reset() { dl_[0].reset(); dl_[1].reset(); vin_ = vinT_; vlL_ = vlR_ = 0.0f; }
    // 1.66 (Nebula Ens Mode): false = Normal (the 1.65 ensemble, bit for bit), true = Vintage: the sweep at 0.55 Hz,
    // a faster (6 Hz), 1.5x deeper flutter and a 7 kHz roll-off on the wet taps (the band limit of an old bucket-
    // brigade ensemble). Switching blends the two in 50 ms: rates and depth glide, no tap jumps. Never called
    // (Nebula FX) = Normal.
    void setVintage(bool on) { vinT_ = on ? 1.0f : 0.0f; }
    bool modeSettled() const { return vin_ == vinT_; }   // 1.80 (Nebula): the last Normal / Vintage blend has finished
    // m (<= kRunMax) samples in place; mix and depth (0..1) of each sample.
    void run(float* __restrict l, float* __restrict r, const float* __restrict mix, const float* __restrict depth, int m)
    {
        int wetN = 0;
        NEBULA_VEC for (int k = 0; k < m; ++k) wetN |= (int)(mix[k] != 0.0f);
        for (int k = 0; k < m; )
        {
            if (--ctl_ <= 0) { ctl_ = 8; step(depth[k]); }
            const int n = std::min(m - k, ctl_);   // these taps last until the next step
            ctl_ -= n - 1;
            dl_[0].write(l + k, n); dl_[1].write(r + k, n);
            const bool vintage = vinT_ != 0.0f || vin_ != 0.0f;
            if (wetN != 0 || vintage)
            {
                float wl[8], wr[8], t[8];
                for (int j = 0; j < 8; ++j) wl[j] = wr[j] = 0.0f;
                for (int i = 0; i < 3; ++i)
                {
                    dl_[0].read(tl_[i], 1 - n, t, n);
                    NEBULA_VEC for (int j = 0; j < n; ++j) wl[j] += t[j];
                    dl_[1].read(tr_[i], 1 - n, t, n);
                    NEBULA_VEC for (int j = 0; j < n; ++j) wr[j] += t[j];
                }
                if (vin_ > 0.0f)
                    for (int j = 0; j < n; ++j)
                    {
                        vlL_ = flushDenormal(vlL_ + vLpA_ * (wl[j] - vlL_));
                        vlR_ = flushDenormal(vlR_ + vLpA_ * (wr[j] - vlR_));
                        wl[j] += vin_ * (vlL_ - wl[j]); wr[j] += vin_ * (vlR_ - wr[j]);
                    }
                NEBULA_VEC for (int j = 0; j < n; ++j)
                {
                    const float dry = 1.0f - 0.5f * mix[k + j], wet = mix[k + j] * 0.45f;
                    l[k + j] = l[k + j] * dry + wl[j] * wet;
                    r[k + j] = r[k + j] * dry + wr[j] * wet;
                }
            }
            k += n;
        }
    }

private:
    // Every 8 samples: the taps (steps of < 0.05 samples: inaudible) and, while Vintage is on or fading, its blend
    // vin_ (0..1 in 50 ms), which also moves the rates and the depth of the flutter.
    void step(float depth)
    {
        const float base = 0.011f * sr_;
        const float dSlow = (0.0005f + 0.0035f * depth) * sr_;
        float dFast = 0.0003f * depth * sr_;
        float si = slowInc_, fi = fastInc_;
        if (vinT_ != 0.0f || vin_ != 0.0f)
        {
            if (vin_ != vinT_)
            {
                // The roll-off states start from 0: at the first step they count 0.4 % of the wet (7 kHz settles in
                // 0.1 ms); back at Normal they are cleared for the next time.
                vin_ += vinT_ > vin_ ? vinStep_ : -vinStep_;
                if (vin_ > 1.0f) vin_ = 1.0f;
                if (vin_ < 0.0f) vin_ = 0.0f;
                if (vinT_ == 0.0f && vin_ == 0.0f) { vlL_ = vlR_ = 0.0f; }
            }
            const float v = vin_;
            dFast = 0.0003f * depth * sr_ * (1.0f + 0.5f * v);
            si = slowInc_ + v * (vSlowInc_ - slowInc_); fi = fastInc_ + v * (vFastInc_ - fastInc_);
        }
        for (int i = 0; i < 3; ++i)
        {
            const float o = (float)i * (1.0f / 3.0f);
            tl_[i] = base + sin01(ps_ + o) * dSlow + sin01(pf_ + o) * dFast;
            tr_[i] = base + sin01(ps_ + o + 0.1667f) * dSlow + sin01(pf_ + o + 0.25f) * dFast;
        }
        ps_ += 8.0f * si; if (ps_ >= 1.0f) ps_ -= 1.0f;
        pf_ += 8.0f * fi; if (pf_ >= 1.0f) pf_ -= 1.0f;
    }

    RunLine dl_[2];
    float sr_ = 44100.0f, ps_ = 0.0f, pf_ = 0.0f, slowInc_ = 0.0f, fastInc_ = 0.0f;
    float tl_[3] = {485, 485, 485}, tr_[3] = {485, 485, 485};
    int ctl_ = 0;
    // 1.66 Vintage
    float vSlowInc_ = 0.0f, vFastInc_ = 0.0f, vinStep_ = 0.01f, vLpA_ = 0.5f;
    float vin_ = 0.0f, vinT_ = 0.0f, vlL_ = 0.0f, vlR_ = 0.0f;
};

// ---------------------------------------------------------------------------
// StereoDelay: filtered feedback with a little cross-feed for width. Max 2 s.
// ---------------------------------------------------------------------------
class StereoDelay
{
public:
    // 1.66: rightSec = the right line's length. Nebula passes 4.05 s (1.80: Ping-Pong reads it at PP Ratio x Dly Time,
    // up to 2 x 2 s; 3.05 s before, the same power-of-two buffer); Nebula FX keeps 2.05 s (the same buffers as before).
    void prepare(double sr, double rightSec = 2.05)
    {
        sr_ = sr;
        const int n = (int)(2.05 * sr) + 4;
        dl_[0].prepare(n); dl_[1].prepare(rightSec > 2.05 ? (int)(rightSec * sr) + 4 : n);
        hpL_.setCutoff(70.0f, sr); hpR_.setCutoff(70.0f, sr);
        timeCoef_ = onePoleCoeff(250.0f, sr);
        fbCoef_ = onePoleCoeff(5.0f, sr);
        ppStep_ = 1.0f / (0.05f * (float)sr);   // 1.66 Stereo <-> Ping-Pong crossfade 50 ms
        toneValid_ = false;
    }
    void reset() { dl_[0].reset(); dl_[1].reset(); lpL_.reset(); lpR_.reset(); hpL_.reset(); hpR_.reset(); fbSnap_ = true; extSnap_ = true; }
    void snapTime(float samples) { time_ = samples; }
    bool modeSettled() const { return ppCur_ == ppT_; }   // 1.80 (Nebula): the last Stereo / Ping-Pong crossfade has finished
    // 1.66 (Nebula Dly Mode / Dly Sat), per block before set(): pingPong false = Stereo (the 1.65 delay), true =
    // Ping-Pong; sat 0..1 = saturation in the feedback path. Both 0 = the 1.65 code path, bit for bit; never called
    // (Nebula FX) = the same. The first call after reset() jumps to the settings (no glide on load).
    // 1.80 (Nebula PP Ratio): ratio = the right line's time / the left line's in Ping-Pong (default 1.5 = 2 : 3, the 1.66
    // lilt bit for bit; 1 = 1 : 1; 0.5 .. 2), gliding like the delay time (a tape-like bend, never a jump).
    void setExt(bool pingPong, float sat, float ratio = 1.5f)
    {
        ppT_ = pingPong ? 1.0f : 0.0f;
        satT_ = clamp(sat, 0.0f, 1.0f);
        ratioT_ = clamp(ratio, 0.5f, 2.0f);
        if (extSnap_ || (ppT_ == 0.0f && ppCur_ == 0.0f)) ratio_ = ratioT_;   // no Ping-Pong playing: no glide to hear
        if (extSnap_) { extSnap_ = false; ppCur_ = ppT_; satCur_ = satT_; }
    }
    // Per block: delay time in samples, feedback 0..0.95, tone Hz, mix 0..1.
    // glideFb: feedback glides ~5 ms (Phase 5 modulation); otherwise it steps as in 1.4.0.
    // 1.66: Dly Sat also darkens the repeats: the tone low-pass goes down by up to 1.2 octaves with it.
    void set(float samples, float fb, float toneHz, bool glideFb = false)
    {
        target_ = clamp(samples, 1.0f, (float)(2.0 * sr_));
        fb_ = clamp(fb, 0.0f, 0.95f);
        if (fbSnap_ || !glideFb) { fbCur_ = fb_; fbSnap_ = false; }
        if (satT_ > 0.0f) toneHz *= std::exp2(-1.2f * satT_);
        // 1.12.2: the tone coefficient (an exp) only when the tone changed.
        if (!toneValid_ || !sameBits(toneHz, tone_)) { toneValid_ = true; tone_ = toneHz; lpL_.setCutoff(toneHz, sr_); lpR_.setCutoff(toneHz, sr_); }
    }
    void process(float& l, float& r, float mix)
    {
        time_ += timeCoef_ * (target_ - time_);
        // Feedback glides (~5 ms) so the Phase 5 mod matrix never steps it; exact when steady.
        if (fbCur_ != fb_) { fbCur_ += fbCoef_ * (fb_ - fbCur_); if (std::fabs(fb_ - fbCur_) < 1.0e-6f) fbCur_ = fb_; }
        if (ppCur_ != 0.0f || ppT_ != 0.0f || satCur_ != 0.0f || satT_ != 0.0f) { processExt(l, r, mix); return; }
        const float wl = dl_[0].readLinear(time_);
        const float wr = dl_[1].readLinear(time_ * 1.013f);
        const float fl = hpL_.process(lpL_.process(0.75f * wl + 0.25f * wr));
        const float fr = hpR_.process(lpR_.process(0.75f * wr + 0.25f * wl));
        dl_[0].write(fbLimit(l + fl * fbCur_, 2.0f));
        dl_[1].write(fbLimit(r + fr * fbCur_, 2.0f));
        const float dry = 1.0f - 0.4f * mix;
        l = l * dry + wl * mix;
        r = r * dry + wr * mix;
    }

private:
    // 1.66 Ping-Pong and Dly Sat. Ping-Pong (p = 1): the input's mono sum enters the left line (Dly Time); the
    // left line's repeats, through the feedback, feed the right line, read at 1.5 x Dly Time (L / R = 2 : 3, synced
    // (1.80: PP Ratio x Dly Time, default 1.5)
    // too: 1/4 on the left, 1/4D on the right); the right line's repeats feed the left line again. Each crossing
    // takes the feedback once, so every echo is Dly Feedbk x the one before, alternating left and right on a
    // 2 + 3 lilt. Stereo (p = 0): the 1.65 delay. In between (50 ms after a switch) the right tap, the feedback
    // sources and what each line is written with are blended, so a switch never jumps (the old repeats re-route).
    // Dly Sat (s): each repeat passes a soft saturation before the tone filters (an offset tanh, unity at low
    // level: quiet repeats decay as before, loud ones round off and thicken; even harmonics; the 70 Hz high-pass
    // after it removes the offset), blended in by s, gliding like the feedback.
    void processExt(float& l, float& r, float mix)
    {
        if (ppCur_ != ppT_)
        {
            ppCur_ += ppT_ > ppCur_ ? ppStep_ : -ppStep_;
            if ((ppT_ > 0.0f && ppCur_ >= ppT_) || (ppT_ == 0.0f && ppCur_ <= 0.0f)) ppCur_ = ppT_;
        }
        if (ratio_ != ratioT_) { ratio_ += timeCoef_ * (ratioT_ - ratio_); if (std::fabs(ratioT_ - ratio_) < 1.0e-6f) ratio_ = ratioT_; }
        const float p = ppCur_;
        const float wl = dl_[0].readLinear(time_);
        float wr;
        if (p == 0.0f) wr = dl_[1].readLinear(time_ * 1.013f);
        else if (p == 1.0f) wr = dl_[1].readLinear(time_ * ratio_);
        else { const float a = dl_[1].readLinear(time_ * 1.013f); wr = a + p * (dl_[1].readLinear(time_ * ratio_) - a); }
        float ul = 0.75f * wl + 0.25f * wr, ur = 0.75f * wr + 0.25f * wl;
        if (p > 0.0f) { ul += p * (wl - ul); ur += p * (wr - ur); }
        if (satCur_ != satT_)
        {
            satCur_ += fbCoef_ * (satT_ - satCur_);
            if (std::fabs(satT_ - satCur_) < 1.0e-6f) satCur_ = satT_;
        }
        if (satCur_ > 0.0f)
        {
            if (!sameBits(satCur_, satSet_))
            {
                satSet_ = satCur_;
                satG_ = 1.0f + 4.0f * satCur_; satIg_ = 1.0f / satG_;
                satB_ = 0.25f * satCur_; satTb_ = fastTanh(satB_);
            }
            ul += satCur_ * ((fastTanh(satG_ * ul + satB_) - satTb_) * satIg_ - ul);
            ur += satCur_ * ((fastTanh(satG_ * ur + satB_) - satTb_) * satIg_ - ur);
        }
        const float fl = hpL_.process(lpL_.process(ul));
        const float fr = hpR_.process(lpR_.process(ur));
        float xl = l + fl * fbCur_, xr = r + fr * fbCur_;
        if (p > 0.0f)
        {
            xl += p * ((0.5f * (l + r) + fr * fbCur_) - xl);
            xr += p * (fl * fbCur_ - xr);
        }
        dl_[0].write(fbLimit(xl, 2.0f));
        dl_[1].write(fbLimit(xr, 2.0f));
        const float dry = 1.0f - 0.4f * mix;
        l = l * dry + wl * mix;
        r = r * dry + wr * mix;
    }

    DelayLine dl_[2];
    OnePoleLP lpL_, lpR_;
    OnePoleHP hpL_, hpR_;
    double sr_ = 44100.0;
    float time_ = 1000.0f, target_ = 1000.0f, fb_ = 0.0f, timeCoef_ = 0.001f;
    float fbCur_ = 0.0f, fbCoef_ = 0.01f, tone_ = 0.0f;
    bool fbSnap_ = true, toneValid_ = false;
    // 1.66 Ping-Pong / Dly Sat
    float ppT_ = 0.0f, ppCur_ = 0.0f, ppStep_ = 0.0005f, satT_ = 0.0f, satCur_ = 0.0f;
    float ratioT_ = 1.5f, ratio_ = 1.5f;   // 1.80 PP Ratio
    float satSet_ = -1.0f, satG_ = 1.0f, satIg_ = 1.0f, satB_ = 0.0f, satTb_ = 0.0f;
    bool extSnap_ = true;
};

// ---------------------------------------------------------------------------
// 1.9 Quality High: the tape saturation run at 2x the sample rate. Halfband FIR (63 taps,
// Kaiser-windowed sinc, beta 9, ~90 dB stopband) up, the same asymmetric tanh + one-pole
// roll-off + dry/sat mix as the 1x stage at 88.2 kHz, halfband FIR down. Polyphase: per input
// sample 32 MACs up + 32 down per channel. Latency 31 samples (0.7 ms) for the whole bus
// (dry and saturated paths stay aligned). Coefficients computed in prepare(); no allocation.
// ---------------------------------------------------------------------------
class TapeHi
{
public:
    static constexpr int kTaps = 63, kHalf = 32;   // even-index (side) taps of the halfband
    void prepare(double sr)
    {
        sr2_ = 2.0 * sr;
        // h[k], k = 0..62, centre 31 = 0.5; side taps nonzero only at even k (odd distance).
        double sum = 0.0, hs[kHalf];
        const double beta = 9.0, i0b = besselI0(beta);
        for (int j = 0; j < kHalf; ++j)
        {
            const double d = (double)(2 * j - 31);                 // odd distance from centre
            const double x = 3.14159265358979323846 * d * 0.5;
            const double r = d / 31.0;
            const double w = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / i0b;
            hs[j] = 0.5 * std::sin(x) / x * w;
            sum += hs[j];
        }
        for (int j = 0; j < kHalf; ++j) h_[j] = (float)(hs[j] * 0.5 / sum);   // DC gain exactly 1
        reset();
    }
    void reset()
    {
        for (auto& c : ch_) c = Chan();
        pos_ = 0;
    }
    // Same parameters as the 1x stage (pre gain, bias, bias offset, make-up, mix, LP cutoff).
    void setCutoff(float hz) { for (auto& c : ch_) c.lp.setCutoff(hz, sr2_); }
    // 1.12.2: left and right run side by side (each channel's sums keep their order: two
    // independent multiply-add chains overlap on an in-order core instead of running back to
    // back). Bit-identical to the 1.9 channel-by-channel loop.
    void process(float& l, float& r, float pre, float bias, float biasOut, float comp, float mix)
    {
        const int p = pos_;
        Chan& a = ch_[0];
        Chan& b = ch_[1];
        // Upsample: even output = 2 * sum h_even * x, odd output = x delayed 15.
        a.x[p] = a.x[p + kHalf] = l;
        b.x[p] = b.x[p + kHalf] = r;
        float ea = 0.0f, eb = 0.0f;
        const float* xa = a.x + p + 1;                     // oldest .. newest (newest = xa[31])
        const float* xb = b.x + p + 1;
        for (int j = 0; j < kHalf; ++j)
        {
            ea += h_[j] * xa[kHalf - 1 - j];
            eb += h_[j] * xb[kHalf - 1 - j];
        }
        const float u0a = 2.0f * ea, u1a = xa[kHalf - 1 - 15];
        const float u0b = 2.0f * eb, u1b = xb[kHalf - 1 - 15];
        // Saturate both high-rate samples (per channel in time order: the one-pole has state).
        const float v0a = sat(a, u0a, pre, bias, biasOut, comp, mix);
        const float v0b = sat(b, u0b, pre, bias, biasOut, comp, mix);
        const float v1a = sat(a, u1a, pre, bias, biasOut, comp, mix);
        const float v1b = sat(b, u1b, pre, bias, biasOut, comp, mix);
        // Downsample: w = sum h_even * v_even + 0.5 * v_odd delayed 16.
        a.ve[p] = a.ve[p + kHalf] = v0a; a.vo[p] = a.vo[p + kHalf] = v1a;
        b.ve[p] = b.ve[p + kHalf] = v0b; b.vo[p] = b.vo[p + kHalf] = v1b;
        const float* va = a.ve + p + 1;
        const float* vb = b.ve + p + 1;
        float oa = 0.0f, ob = 0.0f;
        for (int j = 0; j < kHalf; ++j)
        {
            oa += h_[j] * va[kHalf - 1 - j];
            ob += h_[j] * vb[kHalf - 1 - j];
        }
        oa += 0.5f * a.vo[p + kHalf - 16];                 // centre tap: v_odd 16 inputs ago
        ob += 0.5f * b.vo[p + kHalf - 16];
        l = flushDenormal(oa);
        r = flushDenormal(ob);
        pos_ = (p + 1) & (kHalf - 1);
    }

    // Nebula FX 1.2.1 (Phase 17): n (<= kMaxBlock) samples at once, in place, bit-identical to n calls
    // of process() with the same parameters. Every output sample's FIR sums keep their order
    // (taps j = 0..31, then the centre tap); the loops run across time instead (sample k's sum
    // does not depend on sample k-1's), so the compiler vectorises them over 4 samples. Only
    // the saturation (one-pole state) runs sample by sample. The ring state is left exactly as
    // process() leaves it, so both entry points can be mixed.
    static constexpr int kMaxBlock = 128;
    void processBlock(float* l, float* r, int n, float pre, float bias, float biasOut, float comp, float mix)
    {
        float* io[2] = {l, r};
        for (int c = 0; c < 2; ++c)
        {
            Chan& s = ch_[c];
            float* y = io[c];
            // Linear histories: [0, 32) = the 32 previous samples (oldest first), [32, 32 + n) = this run.
            float X[kHalf + kMaxBlock], VE[kHalf + kMaxBlock], VO[kHalf + kMaxBlock], acc[kMaxBlock];
            for (int i = 0; i < kHalf; ++i) { X[i] = s.x[pos_ + i]; VE[i] = s.ve[pos_ + i]; VO[i] = s.vo[pos_ + i]; }
            for (int k = 0; k < n; ++k) X[kHalf + k] = y[k];
            // Upsample (even phase): acc[k] = sum_j h_[j] * x[k - j], j ascending (as process()).
            for (int k = 0; k < n; ++k) acc[k] = 0.0f;
            for (int j = 0; j < kHalf; ++j)
            {
                const float h = h_[j];
                const float* xs = X + kHalf - j;
                NEBULA_VEC for (int k = 0; k < n; ++k) acc[k] += h * xs[k];
            }
            // Saturation in time order (even then odd high-rate sample, as process()).
            for (int k = 0; k < n; ++k)
            {
                VE[kHalf + k] = sat(s, 2.0f * acc[k], pre, bias, biasOut, comp, mix);
                VO[kHalf + k] = sat(s, X[kHalf + k - 15], pre, bias, biasOut, comp, mix);
            }
            // Downsample: sum_j h_[j] * ve[k - j], then the centre tap (odd phase, 16 samples ago).
            for (int k = 0; k < n; ++k) acc[k] = 0.0f;
            for (int j = 0; j < kHalf; ++j)
            {
                const float h = h_[j];
                const float* vs = VE + kHalf - j;
                NEBULA_VEC for (int k = 0; k < n; ++k) acc[k] += h * vs[k];
            }
            NEBULA_VEC for (int k = 0; k < n; ++k)
            {
                float o = acc[k];
                o += 0.5f * VO[kHalf + k - 16];
                y[k] = flushDenormal(o);
            }
            // Ring state as after n calls of process(): sample k sits at (pos_ + k) & 31 (and + 32).
            for (int k = n > kHalf ? n - kHalf : 0; k < n; ++k)
            {
                const int q = (pos_ + k) & (kHalf - 1);
                s.x[q] = s.x[q + kHalf] = X[kHalf + k];
                s.ve[q] = s.ve[q + kHalf] = VE[kHalf + k];
                s.vo[q] = s.vo[q + kHalf] = VO[kHalf + k];
            }
        }
        pos_ = (pos_ + n) & (kHalf - 1);
    }

private:
    struct Chan
    {
        float x[2 * kHalf] = {}, ve[2 * kHalf] = {}, vo[2 * kHalf] = {};
        OnePoleLP lp;
    };
    static float sat(Chan& s, float x, float pre, float bias, float biasOut, float comp, float mix)
    {
        const float y = s.lp.process((fastTanh(pre * x + bias) - biasOut) * comp);
        return x + mix * (y - x);
    }
    static double besselI0(double x)
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 40; ++k) { t *= (x * 0.5 / k) * (x * 0.5 / k); s += t; }
        return s;
    }
    Chan ch_[2];
    float h_[kHalf] = {};
    double sr2_ = 88200.0;
    int pos_ = 0;
};

// ---------------------------------------------------------------------------
// Output limiter: stereo-linked peak follower, instant attack / smooth release.
// ---------------------------------------------------------------------------
class Limiter
{
public:
    void prepare(double sr) { rel_ = std::exp(-1.0f / (0.25f * (float)sr)); atk_ = onePoleCoeff(0.5f, sr); }
    void reset() { env_ = 0.0f; g_ = 1.0f; }
    void process(float& l, float& r)
    {
        const float p = std::fmax(std::fabs(l), std::fabs(r));
        env_ = p > env_ ? p : env_ * rel_;
        const float target = env_ > kThr ? kThr / env_ : 1.0f;
        g_ += (target < g_ ? atk_ : (1.0f - rel_)) * (target - g_);
        l *= g_; r *= g_;
    }
private:
    static constexpr float kThr = 0.84f;   // ~ -1.5 dBFS before the final soft clip
    float env_ = 0.0f, g_ = 1.0f, rel_ = 0.9999f, atk_ = 0.5f;
};

} // namespace nebula

#endif // NEBULA_FX_H
