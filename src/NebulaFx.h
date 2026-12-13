// NebulaFx.h - Nebula's own DSP building blocks (oscillator morph, ensemble, delay,
// shimmer reverb with freeze, output limiter). Original code by KD for Nebula.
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
            for (int i = 0; i < n; ++i) y[i] += frac * (s1[i] - y[i]);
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
                for (int i = 0; i < n; ++i) y[i] = sin01(t[i]);
                break;
            case 1:
                for (int i = 0; i < n; ++i)
                {
                    const float x = t[i];
                    y[i] = x < 0.25f ? 4.0f * x : (x < 0.75f ? 2.0f - 4.0f * x : 4.0f * x - 4.0f);
                }
                break;
            case 2:
            {
                int edge = 0;                        // any sample next to the step in this run?
                for (int i = 0; i < n; ++i)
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
                for (int i = 0; i < n; ++i)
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
// ---------------------------------------------------------------------------
class Ensemble
{
public:
    void prepare(double sr)
    {
        sr_ = (float)sr;
        dl_[0].prepare((int)(0.03 * sr) + 4);
        dl_[1].prepare((int)(0.03 * sr) + 4);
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
    // mix, depth 0..1. In place.
    void process(float& l, float& r, float mix, float depth)
    {
        // 1.66: Vintage on or fading runs its own copy of this loop (processVintage(), out of line), so the Normal
        // path below is the 1.65 code, bit for bit and at its cost: with the Vintage branches inside this loop the
        // whole plugin measured 2-6 % slower than 1.65 at the defaults (bench, desktop, pinned).
        if (vinT_ != 0.0f || vin_ != 0.0f) { processVintage(l, r, mix, depth); return; }
        dl_[0].write(l); dl_[1].write(r);
        // Tap delays are recomputed every 8 samples (steps of < 0.05 samples: inaudible).
        if (--ctl_ <= 0)
        {
            ctl_ = 8;
            const float base = 0.011f * sr_;
            const float dSlow = (0.0005f + 0.0035f * depth) * sr_;
            const float dFast = 0.0003f * depth * sr_;
            for (int i = 0; i < 3; ++i)
            {
                const float o = (float)i * (1.0f / 3.0f);
                tl_[i] = base + sin01(ps_ + o) * dSlow + sin01(pf_ + o) * dFast;
                tr_[i] = base + sin01(ps_ + o + 0.1667f) * dSlow + sin01(pf_ + o + 0.25f) * dFast;
            }
            ps_ += 8.0f * slowInc_; if (ps_ >= 1.0f) ps_ -= 1.0f;
            pf_ += 8.0f * fastInc_; if (pf_ >= 1.0f) pf_ -= 1.0f;
        }
        float wl = 0.0f, wr = 0.0f;
        for (int i = 0; i < 3; ++i) { wl += dl_[0].readLinear(tl_[i]); wr += dl_[1].readLinear(tr_[i]); }
        const float dry = 1.0f - 0.5f * mix, wet = mix * 0.45f;
        l = l * dry + wl * wet;
        r = r * dry + wr * wet;
    }

private:
    // 1.66: process() while Vintage is on or fading: the same loop with vintageStep() as the control step and the
    // 7 kHz roll-off of the wet taps blended in by vin_.
    __attribute__((noinline)) void processVintage(float& l, float& r, float mix, float depth)
    {
        dl_[0].write(l); dl_[1].write(r);
        if (--ctl_ <= 0)
        {
            ctl_ = 8;
            const float base = 0.011f * sr_;
            const float dSlow = (0.0005f + 0.0035f * depth) * sr_;
            vintageStep(base, dSlow, depth);
        }
        float wl = 0.0f, wr = 0.0f;
        for (int i = 0; i < 3; ++i) { wl += dl_[0].readLinear(tl_[i]); wr += dl_[1].readLinear(tr_[i]); }
        if (vin_ > 0.0f)
        {
            vlL_ = flushDenormal(vlL_ + vLpA_ * (wl - vlL_));
            vlR_ = flushDenormal(vlR_ + vLpA_ * (wr - vlR_));
            wl += vin_ * (vlL_ - wl); wr += vin_ * (vlR_ - wr);
        }
        const float dry = 1.0f - 0.5f * mix, wet = mix * 0.45f;
        l = l * dry + wl * wet;
        r = r * dry + wr * wet;
    }

    // 1.66: the control step while Vintage is on or fading (vin_ glides 0..1 in 50 ms).
    void vintageStep(float base, float dSlow, float depth)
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
        const float dFast = 0.0003f * depth * sr_ * (1.0f + 0.5f * v);
        for (int i = 0; i < 3; ++i)
        {
            const float o = (float)i * (1.0f / 3.0f);
            tl_[i] = base + sin01(ps_ + o) * dSlow + sin01(pf_ + o) * dFast;
            tr_[i] = base + sin01(ps_ + o + 0.1667f) * dSlow + sin01(pf_ + o + 0.25f) * dFast;
        }
        ps_ += 8.0f * (slowInc_ + v * (vSlowInc_ - slowInc_)); if (ps_ >= 1.0f) ps_ -= 1.0f;
        pf_ += 8.0f * (fastInc_ + v * (vFastInc_ - fastInc_)); if (pf_ >= 1.0f) pf_ -= 1.0f;
    }

    DelayLine dl_[2];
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
// Schroeder allpass on a DelayLine.
// ---------------------------------------------------------------------------
class Allpass
{
public:
    void prepare(int len) { len_ = len; d_.prepare(len + 1); }
    void reset() { d_.reset(); }
    float process(float x, float g)
    {
        const float buf = d_.readInt(len_);
        const float v = x - g * buf;
        d_.write(flushDenormal(v));
        return buf + g * v;
    }
private:
    DelayLine d_;
    int len_ = 1;
};

// ---------------------------------------------------------------------------
// 1.49: the delay line of the two-head shifters (OctaveUp, ReverseShift): DelayLine's write() and
// readLinear() with the same arithmetic and buffer size, plus readIn(): readLinear() without its two
// clamps, for a delay the caller keeps inside [1, maxDelay] (the clamps would not change it: the
// same value bit for bit, two compares less per head).
// ---------------------------------------------------------------------------
class HeadLine
{
public:
    void prepare(int maxDelaySamples)
    {
        int size = 16;
        while (size < maxDelaySamples + 2) size <<= 1;
        buf_.assign((size_t)size, 0.0f);
        mask_ = size - 1; maxDelay_ = maxDelaySamples; write_ = 0;
    }
    void reset() { std::fill(buf_.begin(), buf_.end(), 0.0f); write_ = 0; }
    void write(float x) { buf_[(size_t)write_] = x; write_ = (write_ + 1) & mask_; }
    float readIn(float delaySamples) const
    {
        const int   d  = (int)delaySamples;
        const float f  = delaySamples - (float)d;
        const int   i0 = (write_ - d) & mask_;
        const int   i1 = (i0 - 1) & mask_;
        const float a = buf_[(size_t)i0], b = buf_[(size_t)i1];
        return a + f * (b - a);
    }
private:
    std::vector<float> buf_;
    int mask_ = 0, maxDelay_ = 0, write_ = 0;
};

// 1.49: sin01(p) for p in [0, 0.5] (the shifters' windows, p = phase / 2): the same polynomial, without
// the wrap that only p >= 1 needs (same value bit for bit).
inline float sin01h(float p)
{
    const float x = 1.0f - 2.0f * p;
    float y = 4.0f * x * (1.0f - std::fabs(x));
    y = 0.225f * (y * std::fabs(y) - y) + y;
    return y;
}

// ---------------------------------------------------------------------------
// Octave-up pitch shifter: two crossfaded read heads sweeping a short window.
// 1.32: any ratio (setRatio: the heads sweep at (ratio - 1) samples per sample; below 1 the delay
// grows). The default sweep 1 / kWin is the octave of 1.31 and before, the same value bit for bit;
// a ratio change keeps the delay continuous (only the sweep speed changes): no click.
// 1.49: ph stays in [0, 1] (the wrap below; ph + 1 can round to exactly 1), so both delays lie in
// [1, kWin + 1] <= the line's kWin + 8: readIn() reads what readLinear() did.
// ---------------------------------------------------------------------------
class OctaveUp
{
public:
    void prepare() { d_.prepare(kWin + 8); }
    void reset() { d_.reset(); ph_ = 0.0f; }
    void setRatio(float r) { inc_ = (r - 1.0f) / kWin; }
    float process(float x)
    {
        d_.write(x);
        float p2 = ph_ + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        const float a = d_.readIn(1.0f + kWin * (1.0f - ph_));
        const float b = d_.readIn(1.0f + kWin * (1.0f - p2));
        const float wa = sin01h(ph_ * 0.5f), wb = sin01h(p2 * 0.5f);   // sin(pi*ph): 0 at the jumps
        ph_ += inc_; if (ph_ >= 1.0f) ph_ -= 1.0f; else if (ph_ < 0.0f) ph_ += 1.0f;
        return (a * wa * wa + b * wb * wb);
    }
private:
    static constexpr float kWin = 2048.0f;
    HeadLine d_;
    float ph_ = 0.0f, inc_ = 1.0f / kWin;
};

// ---------------------------------------------------------------------------
// 1.32 ReverseShift: the shimmer read backwards. Two heads half a grain apart start at the newest
// sample and read towards the past at `ratio` x real time (the delay grows by 1 + ratio samples per
// sample), each under a sin^2 window (the two windows sum to 1). Each grain plays the last span /
// (1 + ratio) samples backwards and pitched by the ratio: a reverse cascade. span = 0.5 s; the
// line is allocated in prepare(). The delay is continuous when the ratio changes.
// 1.49: inc > 0 keeps ph in [0, 1), so the delays lie in [1, span + 1] <= the line's span + 8 (readIn()).
// ---------------------------------------------------------------------------
class ReverseShift
{
public:
    void prepare(double sr)
    {
        span_ = (float)(0.5 * sr);
        d_.prepare((int)span_ + 8);
        reset();
    }
    void reset() { d_.reset(); ph_ = 0.0f; }
    void setRatio(float r) { inc_ = (1.0f + r) / span_; }
    float process(float x)
    {
        d_.write(x);
        float p2 = ph_ + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        const float a = d_.readIn(1.0f + span_ * ph_);
        const float b = d_.readIn(1.0f + span_ * p2);
        const float wa = sin01h(ph_ * 0.5f), wb = sin01h(p2 * 0.5f);
        ph_ += inc_; if (ph_ >= 1.0f) ph_ -= 1.0f;
        return a * wa * wa + b * wb * wb;
    }
private:
    HeadLine d_;
    float span_ = 22050.0f, ph_ = 0.0f, inc_ = 3.0f / 22050.0f;
};

// ---------------------------------------------------------------------------
// LushShift (1.8): 4 read heads, each with its own window length (61/71/79/89 ms, jittered
// +-12 % per grain by a fixed-seed PRNG, so the grain pattern never repeats exactly and no
// fixed grain rate is heard as a metallic buzz). Each head sweeps its delay at (ratio - 1)
// samples per sample; the jumps happen where its sin^2 window is 0. Output = window-weighted
// average of the heads (unity gain, never above the largest head). The delay is continuous
// when the ratio changes (only the sweep speed changes), so Shim Interval steps never click.
// 1.49: each ph stays in [0, 1] and each window below 1.12 x 89 ms, so the delays lie in
// [1, win + 1] inside the line (0.105 s + 8): readIn() reads what readLinear() did.
// ---------------------------------------------------------------------------
class LushShift
{
public:
    void prepare(double sr)
    {
        static const float ms[kHeads] = {61.0f, 71.0f, 79.0f, 89.0f};
        for (int i = 0; i < kHeads; ++i) base_[i] = ms[i] * 0.001f * (float)sr;
        d_.prepare((int)(0.105 * sr) + 8);   // 89 ms * 1.12 + margin
        reset();
    }
    void reset()
    {
        d_.reset();
        rng_.reseed(0x6C8E9CF5u);
        for (int i = 0; i < kHeads; ++i) { ph_[i] = (float)i * (1.0f / kHeads); win_[i] = base_[i]; }
        setRatio(ratio_);
    }
    void setRatio(float r)
    {
        ratio_ = r;
        for (int i = 0; i < kHeads; ++i) inc_[i] = (r - 1.0f) / win_[i];
    }
    float process(float x)
    {
        d_.write(x);
        // 1.2.1: the 4 window weights first, in a loop the compiler vectorises (same values).
        float ws[kHeads];
        for (int i = 0; i < kHeads; ++i) { float w = sin01h(ph_[i] * 0.5f); w *= w; ws[i] = w; }   // sin^2(pi*ph)
        float num = 0.0f, den = 0.0f;
        for (int i = 0; i < kHeads; ++i)
        {
            const float w = ws[i];
            num += w * d_.readIn(1.0f + win_[i] * (1.0f - ph_[i]));   // 1.49: in [1, win + 1] (see above)
            den += w;
            ph_[i] += inc_[i];
            if (ph_[i] >= 1.0f)     { ph_[i] -= 1.0f; newGrain(i); }
            else if (ph_[i] < 0.0f) { ph_[i] += 1.0f; newGrain(i); }
        }
        return num / (den > 0.6f ? den : 0.6f);
    }
private:
    static constexpr int kHeads = 4;
    void newGrain(int i)
    {
        win_[i] = base_[i] * (0.88f + 0.24f * rng_.nextFloat());
        inc_[i] = (ratio_ - 1.0f) / win_[i];
    }
    HeadLine d_;
    Xorshift32 rng_;
    float base_[kHeads] = {}, win_[kHeads] = {}, ph_[kHeads] = {}, inc_[kHeads] = {};
    float ratio_ = 2.0f;
};

// ---------------------------------------------------------------------------
// Shimmer reverb: pre-delay -> diffusion (+ Bloom) -> 8-line FDN, octave-up shimmer
// fed back into the input, and Freeze (input muted, loop made lossless).
// ---------------------------------------------------------------------------
class ShimmerReverb
{
public:
    // 1.66: vast = also allocate for Rev Mode Vast (Nebula): the 8 lines kVastScale x longer (+128 samples of
    // modulation room) and its 8 in-loop allpasses. false (Nebula FX) = the buffers of 1.65, nothing more. A longer
    // line reads what the shorter one did (the same samples, the same clamps never reached): same sound.
    void prepare(double sr, bool vast = false)
    {
        sr_ = (float)sr;
        const float k = sr_ / 44100.0f;
        vastReady_ = vast;
        pre_[0].prepare((int)(0.26 * sr) + 4); pre_[1].prepare((int)(0.26 * sr) + 4);
        static const int dif[2][4] = {{142, 107, 379, 277}, {151, 113, 367, 293}};
        static const int blm[2][2] = {{1601, 2311}, {1693, 2203}};
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 4; ++i) diff_[c][i].prepare((int)(dif[c][i] * k));
            for (int i = 0; i < 2; ++i) bloom_[c][i].prepare((int)(blm[c][i] * k));
        }
        static const float base[8] = {1031, 1327, 1523, 1871, 2153, 2459, 2803, 3109};
        for (int i = 0; i < 8; ++i)
        {
            base_[i] = base[i] * k;
            line_[i].prepare(vast ? (int)(base_[i] * 2.0f * kVastScale) + 128 : (int)(base_[i] * 2.0f) + 64);
        }
        shift_.prepare();
        shHp_.setCutoff(350.0f, sr); shLp_.setCutoff(5500.0f, sr);
        modInc_ = 0.31f / sr_;
        // 1.8 Lush: per-line LFO rates (Hz, incommensurate), depths (samples) and in-loop allpasses.
        static const float lr[8] = {0.113f, 0.167f, 0.229f, 0.283f, 0.311f, 0.373f, 0.419f, 0.467f};
        static const float ld[8] = {7.0f, 9.0f, 11.0f, 8.0f, 10.0f, 12.0f, 9.0f, 11.0f};
        static const int la[8] = {67, 89, 109, 131, 151, 173, 193, 211};
        for (int i = 0; i < 8; ++i)
        {
            lInc_[i] = lr[i] / sr_;
            lDepth_[i] = ld[i] * k;
            lap_[i].prepare((int)(la[i] * k));
            // 1.66 Vast: a second, longer allpass per line (primes near 2.4 x la: the echoes of the long lines
            // are spread as densely as Lush spreads its own).
            static const int va[8] = {163, 211, 263, 313, 359, 421, 463, 509};
            if (vast) vap_[i].prepare((int)(va[i] * k));
        }
        vastStep_ = kTick / (1.5f * sr_);   // 1.66 Vast <-> Classic / Lush: the line lengths move in 1.5 s
        lshift_.prepare(sr);
        // 1.32 shimmer extensions (allocated here; idle until setShimmerExt() asks for them).
        shift2_.prepare(); lshift2_.prepare(sr); rev_[0].prepare(sr); rev_[1].prepare(sr);
        xStep_ = 1.0f / (0.05f * sr_);                        // Reverse crossfade 50 ms
        blCoef_ = 1.0f - std::exp(-1.0f / (0.02f * sr_));     // Shim Blend glide ~20 ms
        swFall_ = 1.0f - std::exp(-1.0f / (0.005f * sr_));    // Swell: duck in ~5 ms
        swRiseIn_ = 1.0f - std::exp(-1.0f / (0.9f * sr_));    //        input back in ~0.9 s
        swRiseSh_ = 1.0f - std::exp(-1.0f / (2.5f * sr_));    //        shimmer back in ~2.5 s
        swHoldLen_ = (int)(0.03f * sr_);
        gValid_ = dampValid_ = false;
        reset();
    }
    void reset()
    {
        runAt_ = runLen_ = 0;
        for (auto& d : pre_) d.reset();
        for (auto& c : diff_) for (auto& a : c) a.reset();
        for (auto& c : bloom_) for (auto& a : c) a.reset();
        for (int i = 0; i < 8; ++i) { line_[i].reset(); lp_[i] = 0.0f; len_[i] = lenCur_[i] = lenT_[i]; lenInc_[i] = 0.0f; }
        shift_.reset(); shHp_.reset(); shLp_.reset();
        shimFb_ = 0.0f;
        pd_ = pdT_;
        resetLush();
        lushSnap_ = true;   // the next setLush() jumps to its target (load / hard reset)
        // 1.32: extensions at their targets (no glide on a hard reset), idle lines cleared.
        shift2_.reset(); lshift2_.reset(); rev_[0].reset(); rev_[1].reset();
        bl_ = blT_; revX_ = revT_; swIn_ = swSh_ = 1.0f; swHold_ = 0;
        extOn_ = bl_ > 0.0f || revX_ > 0.0f;
        for (auto& a : vap_) a.reset();
        vastSnap_ = true;   // 1.66: the next setVast() jumps to its target
    }

    // 1.66 Rev Mode Vast (Nebula), called every tick before set(), after setLush() (Vast runs on the Lush loop,
    // or on the Classic loop where Lush is not available: Quality Eco). Vast = the 8 lines kVastScale (2.4) x longer
    // (a hall 2.4 x larger: sparser, slower-building early echoes, a deeper bloom), Size mapped to a longer decay
    // (vastDecay(): 3 s at Size 0, 30 s at 100 %), the Lush line modulation twice as deep and a second, longer
    // allpass in each line against the flutter and ringing of long lines. A switch moves the line lengths (as a
    // Rev Size move does: no tap ever jumps) in 1.5 s, geometric, so the tail bends at most ~1.5 semitones while it
    // grows or shrinks; while Freeze holds the loop the move waits (a frozen tail is never re-pitched). Never
    // called (Nebula FX), or false since the last reset = the 1.65 reverb, bit for bit.
    // 1.80 (Nebula): the last Classic / Lush / Vast crossfade has finished.
    bool modeSettled() const { return lushCur_ == lushT_ && vastCur_ == vastT_; }
    void setVast(bool vast)
    {
        vastT_ = vast && vastReady_ ? 1.0f : 0.0f;
        if (vastSnap_) { vastSnap_ = false; vastCur_ = vastT_; }
        if (vastT_ > 0.0f) vastOn_ = true;
    }
    // 1.66: the decay time (-60 dB) of the reverb at a Size (0..1): Classic / Lush 1.2 + 28 s^2 (as since 1.7),
    // Vast 2.9 + 26.1 s^1.5 (longer at every Size, 30 s at the top).
    static float classicDecay(float size) { return 1.2f + 28.0f * size * size; }
    // (The second allpass makes each pass a little longer than its line: measured 3.2 s at Size 0, ~30 s at 100 %.)
    static float vastDecay(float size) { return 2.9f + 26.1f * size * std::sqrt(size); }

    // 1.32 (Nebula): Classic shimmer interval (0 +12, 1 +7, 2 +19, 3 -12 st, like Shim Intvl),
    // Shim Blend 0..1 (a second shifter a fifth above the interval, Classic and Lush), mode bits:
    // 1 = Reverse (backwards heads, 50 ms crossfade), 2 = Swell (swellTrigger() ducks and re-swells
    // the input and the shimmer). Called every tick after setLush(). Never called = the 1.31 path;
    // (0, 0, 0) = the 1.31 path too once a Blend / Reverse / Swell has faded out.
    void setShimmerExt(int classicInterval, float blend, int mode)
    {
        static const float ratio[4] = {2.0f, 1.4983071f, 2.9966142f, 0.5f};
        const int ci = classicInterval < 0 ? 0 : (classicInterval > 3 ? 3 : classicInterval);
        if (ci != cIv_) { cIv_ = ci; shift_.setRatio(ratio[ci]); }
        // The active interval (Lush: its own, Classic: ci); Blend's voice = 1.5 x that ratio.
        const float r = lushT_ > 0.0f ? ratio[interval_] : ratio[ci];
        if (r != extRatio_)
        {
            extRatio_ = r;
            shift2_.setRatio(r * 1.5f); lshift2_.setRatio(r * 1.5f);
            rev_[0].setRatio(r); rev_[1].setRatio(r * 1.5f);
        }
        const float b = blend < 0.0f ? 0.0f : (blend > 1.0f ? 1.0f : blend);
        if (b > 0.0f && bl_ == 0.0f && blT_ == 0.0f) { shift2_.reset(); lshift2_.reset(); rev_[1].reset(); }
        blT_ = b;
        const float rv = (mode & 1) ? 1.0f : 0.0f;
        if (rv > 0.0f && revX_ == 0.0f && revT_ == 0.0f) { rev_[0].reset(); rev_[1].reset(); }
        revT_ = rv;
        swellOn_ = (mode & 2) != 0;
        extOn_ = blT_ > 0.0f || bl_ > 0.0f || revT_ > 0.0f || revX_ > 0.0f;
    }
    // 1.32 Swell: a new note. Ignored unless Swell is on.
    void swellTrigger() { if (swellOn_) swHold_ = swHoldLen_; }

    // 1.8 Rev Mode, called every tick before set(): lush false = Classic (the 1.7 algorithm,
    // bit-exact), true = Lush. Switching crossfades over ~100 ms. interval: 0 +12, 1 +7,
    // 2 +19, 3 -12 semitones (Lush shimmer only).
    void setLush(bool lush, int interval)
    {
        static const float ratio[4] = {2.0f, 1.4983071f, 2.9966142f, 0.5f};
        const int iv = interval < 0 ? 0 : (interval > 3 ? 3 : interval);
        if (iv != interval_ || !ratioSet_)
        {
            interval_ = iv; ratioSet_ = true;
            lshift_.setRatio(ratio[iv]);
            const float fc = clamp(9000.0f / ratio[iv], 2500.0f, 9000.0f);   // keep re-pitched highs down
            lPre_[0].setCutoff(fc, sr_); lPre_[1].setCutoff(fc, sr_);
        }
        lushT_ = lush ? 1.0f : 0.0f;
        if (lushSnap_) { lushSnap_ = false; lushCur_ = lushT_; }
        if (lushCur_ == lushT_) lushInc_ = 0.0f;
        else lushInc_ = (lushT_ > lushCur_ ? 1.0f : -1.0f) * (kTick / (0.1f * sr_)) / kTick;
        const bool on = lushT_ > 0.0f || lushCur_ > 0.0f;
        if (!on && lushOn_) resetLush();                     // back to Classic: clear Lush state
        lushOn_ = on;
    }
    // Called every kTick samples (Nebula's 128-sample FX grid). size/damp/bloom/shimmer/freeze
    // in 0..1, preMs 0..250. Line lengths glide per call and are ramped sample by sample in
    // process(), so a Rev Size change (or the Space / Dream macros) never steps a delay tap.
    void set(float size, float preMs, float damp, float bloom, float shimmer, float freeze)
    {
        runAt_ = runLen_ = 0;   // 1.20.1: a run computed with the old settings is void (beginRun() after set())
        float scale = 0.5f + 1.5f * size;
        float rt = 1.2f + 28.0f * size * size;          // seconds
        if (vastOn_)   // 1.66 Vast (setVast): longer lines, longer decay, blended by vastCur_ (0..1)
        {
            if (vastCur_ != vastT_ && freeze < 1.0e-3f)
            {
                vastCur_ += vastT_ > vastCur_ ? vastStep_ : -vastStep_;
                if (vastCur_ > 1.0f) vastCur_ = 1.0f;
                if (vastCur_ < 0.0f) vastCur_ = 0.0f;
            }
            const float v = vastCur_;
            scale *= std::exp2(kVastLog2 * v);
            const float rv = vastDecay(size);
            // Level: with lines 2.4 x longer a steady sound builds up less energy (about decay time / line length):
            // the wet is raised by sqrt(2.4 x Classic decay / Vast decay) (+2.9 dB at Size 70 %), so Vast plays at
            // the level of Classic / Lush.
            vastGain_ = 1.0f + v * (std::sqrt(kVastScale * rt / rv) - 1.0f);
            rt += v * (rv - rt);
            if (v == 0.0f && vastT_ == 0.0f) { vastOn_ = false; for (auto& a : vap_) a.reset(); }   // back: Lush / Classic again
        }
        for (int i = 0; i < 8; ++i)
        {
            lenT_[i] = std::round(base_[i] * scale);           // integer target: exact readInt when steady
            len_[i] += 0.02f * (lenT_[i] - len_[i]);          // slow glide (per block)
            if (std::fabs(lenT_[i] - len_[i]) < 0.01f) len_[i] = lenT_[i];
            const float d = len_[i] - lenCur_[i];
            if (std::fabs(d) < 1.0e-3f) { lenCur_[i] = len_[i]; lenInc_[i] = 0.0f; }
            else lenInc_[i] = d * (1.0f / kTick);
            // 1.12.2: pow() only when the line length or the decay time changed.
            if (!gValid_ || !sameBits(len_[i], gLen_[i]) || !sameBits(rt, gRt_))
            { gLen_[i] = len_[i]; gPow_[i] = std::pow(10.0f, -3.0f * len_[i] / (rt * sr_)); }
            const float g = gPow_[i];
            gain_[i] = g + (1.0f - g) * freeze;               // freeze: lossless loop
        }
        gValid_ = true; gRt_ = rt;
        const float fc = 18000.0f * (1.0f - 0.92f * damp);
        if (!dampValid_ || !sameBits(fc, dampFc_)) { dampValid_ = true; dampFc_ = fc; dampExp_ = 1.0f - std::exp(-kTwoPi * fc / sr_); }
        const float a = dampExp_;
        dampA_ = a + (1.0f - a) * freeze;
        pdT_ = std::round(clamp(preMs, 0.0f, 250.0f) * 0.001f * sr_) + 1.0f;
        steady_ = pd_ == pdT_;
        for (int i = 0; i < 8; ++i) steady_ = steady_ && len_[i] == lenT_[i] && lenInc_[i] == 0.0f;
        bloom_g_ = 0.45f + 0.3f * bloom; bloomMix_ = bloom;
        shim_ = clamp(shimmer, 0.0f, 1.0f) * 0.45f * (1.0f - freeze);   // hard limit on shimmer feedback
        inGain_ = 1.0f - freeze;
        modDepth_ = 6.0f * (1.0f - freeze);
    }
    // Returns wet signal in wl/wr.
    void process(float inL, float inR, float& wl, float& wr)
    {
        if (swellOn_ || swIn_ < 1.0f || swSh_ < 1.0f) { const float g = swellStep(); inL *= g; inR *= g; }   // 1.32
        if (vastOn_)   // 1.66 Vast: the Lush loop (the Classic one in Eco) with the Vast additions, its level
        {
            if (lushOn_) processLush<true>(inL, inR, wl, wr);
            else processClassic(inL, inR, wl, wr);
            wl *= vastGain_; wr *= vastGain_;
            return;
        }
        if (lushOn_) { processLush<false>(inL, inR, wl, wr); return; }
        processClassic(inL, inR, wl, wr);
    }

private:
    // The Classic loop (the 1.7 algorithm; 1.66: moved out of process() as it was, for Vast in Eco).
    void processClassic(float inL, float inR, float& wl, float& wr)
    {
        float x[2];
        input(inL, inR, x);

        float o[8];
        const float m0 = sin01(mod_) * modDepth_, m1 = sin01(mod_ + 0.37f) * modDepth_;
        mod_ += modInc_; if (mod_ >= 1.0f) mod_ -= 1.0f;
        float sum = 0.0f;
        for (int i = 0; i < 8; ++i)
        {
            float y;
            const float L = lenCur_[i];
            if (i == 1 || i == 6)      y = line_[i].readLinear(L + m0);   // modulated lines
            else if (i == 3 || i == 4) y = line_[i].readLinear(L + m1);
            else if (steady_)          y = line_[i].readInt((int)L);
            else                       y = line_[i].readLinear(L);
            lenCur_[i] += lenInc_[i];
            lp_[i] = flushDenormal(lp_[i] + dampA_ * (y - lp_[i]));
            o[i] = lp_[i] * gain_[i];
            sum += o[i];
        }
        sum *= 0.25f;                                          // Householder: y = o - 2/N * sum
        for (int i = 0; i < 8; ++i)
        {
            const float in = (i & 1) ? x[1] : x[0];
            const float sgn = (i & 2) ? -1.0f : 1.0f;
            line_[i].write(fbLimit(o[i] - sum + sgn * in, 3.0f));
        }
        wl = 0.35f * (o[0] - o[2] + o[4] - o[6]);
        wr = 0.35f * (o[1] - o[3] + o[5] - o[7]);

        // Shimmer: octave up of the tail, band-limited, soft-limited, back into the input.
        if (shim_ <= 0.0f) { shimFb_ = 0.0f; return; }
        if (extOn_ || swSh_ < 1.0f)   // 1.32: Blend / Reverse / Swell
        {
            const float h = shHp_.process(0.5f * (wl + wr));
            float s = shimExt(h, shift_.process(h), false);
            s = shLp_.process(s) * shim_ * swShGain();
            shimFb_ = fbLimit(s, 0.5f);
            return;
        }
        float s = shift_.process(shHp_.process(0.5f * (wl + wr)));
        s = shLp_.process(s) * shim_;
        shimFb_ = fbLimit(s, 0.5f);
    }

public:
    // 1.20.1 (Nebula Phase 29 / FX, CPU; same output bit for bit): called before a run of m
    // process() calls with no set() in between (m <= 128). The pre-delay output of sample k of the
    // run was written before the run whenever the pre-delay is at least k + 2 samples long (the
    // pre-delay glide does not depend on the signal, so it is replayed here with the same
    // expressions), so the input diffusion of those samples runs here allpass by allpass (each
    // allpass sees the same inputs in the same order: same values) instead of sample by sample
    // through the whole chain; process() takes them from xRun_ and runs the rest as before.
    void beginRun(int m)
    {
        runAt_ = runLen_ = 0;
        if (m > kRunMax) m = kRunMax;
        float* v0 = xRun_[0]; float* v1 = xRun_[1];
        int len = 0;
        if (steady_)
        {
            const int pd = (int)pd_;   // readInt clamps to [1, maxDelay]; the run needs pd - 1 - k >= 1
            if (pd > pre_[0].maxDelay() || pd > pre_[1].maxDelay()) return;
            len = std::min(m, pd - 1);
            for (int k = 0; k < len; ++k) { v0[k] = pre_[0].readInt(pd - 1 - k); v1[k] = pre_[1].readInt(pd - 1 - k); }
        }
        else
        {
            // The glide and readLinear() of input(), with the read index taken relative to the
            // write position at the start of the run (DelayLine::readLinear's own arithmetic).
            const float maxD = (float)std::min(pre_[0].maxDelay(), pre_[1].maxDelay());
            if (pre_[0].maxDelay() != pre_[1].maxDelay()) return;
            float p = pd_;
            for (; len < m; ++len)
            {
                float np = p + 0.0005f * (pdT_ - p);
                if (std::fabs(pdT_ - np) < 0.01f) np = pdT_;
                float D = np;
                if (D < 1.0f) D = 1.0f;
                if (D > maxD) D = maxD;
                const int d = (int)D;
                if (d < len + 2) break;            // would read a sample written inside the run
                const float f = D - (float)d;
                const int k = len;
                { const float a = pre_[0].readInt(d - k - 1), b = pre_[0].readInt(d - k); v0[k] = a + f * (b - a); }
                { const float a = pre_[1].readInt(d - k - 1), b = pre_[1].readInt(d - k); v1[k] = a + f * (b - a); }
                p = np;
            }
            pd_ = p;   // as after len calls of input()
        }
        if (len < 1) return;
        m = len;
        for (int i = 0; i < 4; ++i)
        {
            Allpass& a0 = diff_[0][i]; Allpass& a1 = diff_[1][i];
            for (int k = 0; k < m; ++k) v0[k] = a0.process(v0[k], 0.62f);
            for (int k = 0; k < m; ++k) v1[k] = a1.process(v1[k], 0.62f);
        }
        if (bloomMix_ > 0.001f)
        {
            float b[kRunMax];
            for (int c = 0; c < 2; ++c)
            {
                float* v = xRun_[c];
                Allpass& a = bloom_[c][0]; Allpass& bb = bloom_[c][1];
                for (int k = 0; k < m; ++k) b[k] = a.process(v[k], bloom_g_);
                for (int k = 0; k < m; ++k) b[k] = bb.process(b[k], bloom_g_);
                for (int k = 0; k < m; ++k) v[k] += bloomMix_ * (b[k] - v[k]);
            }
        }
        for (int k = 0; k < m; ++k) { v0[k] = v0[k] * inGain_; v1[k] = v1[k] * inGain_; }
        runLen_ = m;
    }

private:
    static constexpr int kRunMax = 128;
    float xRun_[2][kRunMax] = {};
    int runAt_ = 0, runLen_ = 0;

    // Pre-delay + input diffusion of one sample (from the run computed in beginRun() when there is one).
    void input(float inL, float inR, float* x)
    {
        pre_[0].write(inL + shimFb_); pre_[1].write(inR + shimFb_);
        if (runAt_ < runLen_) { x[0] = xRun_[0][runAt_]; x[1] = xRun_[1][runAt_]; ++runAt_; return; }
        if (steady_) { x[0] = pre_[0].readInt((int)pd_); x[1] = pre_[1].readInt((int)pd_); }
        else
        {
            pd_ += 0.0005f * (pdT_ - pd_);
            if (std::fabs(pdT_ - pd_) < 0.01f) pd_ = pdT_;
            x[0] = pre_[0].readLinear(pd_); x[1] = pre_[1].readLinear(pd_);
        }
        diffuse(x);
    }

    // Input diffusion (+ Bloom) of both channels. 1.12.2: left and right side by side (each
    // channel's allpass chain in its own order), so the two chains overlap on an in-order core.
    void diffuse(float* x)
    {
        float v0 = x[0], v1 = x[1];
        for (int i = 0; i < 4; ++i) { v0 = diff_[0][i].process(v0, 0.62f); v1 = diff_[1][i].process(v1, 0.62f); }
        if (bloomMix_ > 0.001f)
        {
            const float b0 = bloom_[0][1].process(bloom_[0][0].process(v0, bloom_g_), bloom_g_);
            const float b1 = bloom_[1][1].process(bloom_[1][0].process(v1, bloom_g_), bloom_g_);
            v0 += bloomMix_ * (b0 - v0);
            v1 += bloomMix_ * (b1 - v1);
        }
        x[0] = v0 * inGain_; x[1] = v1 * inGain_;
    }

    void resetLush()
    {
        for (auto& a : lap_) a.reset();
        for (int i = 0; i < 8; ++i) lPh_[i] = (float)i * 0.125f;
        lshift_.reset(); lPre_[0].reset(); lPre_[1].reset();
    }

    // Lush (and the Classic <-> Lush crossfade, amount a): same input stage, Householder FDN,
    // limits and outputs as Classic; differences are blended in by a.
    // 1.66: V = Vast on (vastOn_): the line modulation (1 + vastCur_) x as deep and the second allpass of each line
    // blended in by a x vastCur_ (so it leaves with the Lush crossfade on a switch to Classic); V false = the 1.65 Lush loop, the same expressions.
    template <bool V>
    void processLush(float inL, float inR, float& wl, float& wr)
    {
        float x[2];
        input(inL, inR, x);

        const float a = lushCur_;
        lushCur_ += lushInc_;
        if ((lushInc_ > 0.0f && lushCur_ >= lushT_) || (lushInc_ < 0.0f && lushCur_ <= lushT_))
        { lushCur_ = lushT_; lushInc_ = 0.0f; }
        const float ca = 1.0f - a;
        const float m0 = sin01(mod_) * modDepth_, m1 = sin01(mod_ + 0.37f) * modDepth_;
        mod_ += modInc_; if (mod_ >= 1.0f) mod_ -= 1.0f;
        float ld = a * modDepth_ * (1.0f / 6.0f);       // Lush depth: 0 while frozen, like Classic
        if constexpr (V) ld *= 1.0f + vastCur_;
        // 1.2.1 (FX) / same for Nebula: the 8 read offsets (line LFOs) first, in their own loop
        // the compiler vectorises (same expression per line, so the same values bit for bit).
        const float cmv[8] = {0.0f, m0, 0.0f, m1, m1, 0.0f, m0, 0.0f};
        float offs[8];
        for (int i = 0; i < 8; ++i)
        {
            offs[i] = ca * cmv[i] + ld * lDepth_[i] * sin01(lPh_[i]);
            float ph = lPh_[i] + lInc_[i];
            if (ph >= 1.0f) ph -= 1.0f;
            lPh_[i] = ph;
        }
        float o[8], sum = 0.0f;
        for (int i = 0; i < 8; ++i)
        {
            const float off = offs[i];
            const float y = line_[i].readLinear(lenCur_[i] + off);
            lenCur_[i] += lenInc_[i];
            lp_[i] = flushDenormal(lp_[i] + dampA_ * (y - lp_[i]));
            float v = lp_[i];
            v += a * (lap_[i].process(v, 0.45f) - v);            // in-loop diffusion (lossless at a = 1)
            if constexpr (V) v += a * vastCur_ * (vap_[i].process(v, 0.5f) - v);   // 1.66 Vast (lossless at 1; x a: gone with Lush)
            o[i] = v * gain_[i];
            sum += o[i];
        }
        sum *= 0.25f;
        for (int i = 0; i < 8; ++i)
        {
            const float in = (i & 1) ? x[1] : x[0];
            const float sgn = (i & 2) ? -1.0f : 1.0f;
            line_[i].write(fbLimit(o[i] - sum + sgn * in, 3.0f));
        }
        wl = 0.35f * (o[0] - o[2] + o[4] - o[6]);
        wr = 0.35f * (o[1] - o[3] + o[5] - o[7]);

        if (shim_ <= 0.0f) { shimFb_ = 0.0f; return; }
        const float h = shHp_.process(0.5f * (wl + wr));
        if (extOn_ || swSh_ < 1.0f)   // 1.32: Blend / Reverse / Swell (the Lush heads after the pre-shift low-pass)
        {
            const float hp = lPre_[1].process(lPre_[0].process(h));
            float s = shimExt(hp, lshift_.process(hp), true);
            if (a < 1.0f) { const float c = shift_.process(h); s = c + a * (s - c); }
            s = shLp_.process(s) * shim_ * swShGain();
            shimFb_ = fbLimit(s, 0.5f);
            return;
        }
        float s = lshift_.process(lPre_[1].process(lPre_[0].process(h)));
        if (a < 1.0f) { const float c = shift_.process(h); s = c + a * (s - c); }
        s = shLp_.process(s) * shim_;
        shimFb_ = fbLimit(s, 0.5f);
    }

    // 1.32: the shimmer voice s (from the main shifter, input h) with Blend and Reverse.
    float shimExt(float h, float s, bool lush)
    {
        if (bl_ != blT_)
        {
            bl_ += blCoef_ * (blT_ - bl_);
            if (std::fabs(blT_ - bl_) < 1.0e-5f) bl_ = blT_;
        }
        if (revX_ != revT_)
        {
            revX_ += revT_ > revX_ ? xStep_ : -xStep_;
            if ((revT_ > 0.0f && revX_ >= revT_) || (revT_ == 0.0f && revX_ <= 0.0f)) revX_ = revT_;
        }
        const float b = bl_, x = revX_;
        float out = s;
        if (b > 0.0f) out = s * (1.0f - 0.3f * b) + 0.7f * b * (lush ? lshift2_.process(h) : shift2_.process(h));
        if (x > 0.0f)
        {
            float r = rev_[0].process(h);
            if (b > 0.0f) r = r * (1.0f - 0.3f * b) + 0.7f * b * rev_[1].process(h);
            out += x * (r - out);
        }
        if (bl_ == 0.0f && revX_ == 0.0f && blT_ == 0.0f && revT_ == 0.0f) extOn_ = false;
        return out;
    }
    // 1.32 Swell, per sample: a note (swellTrigger) holds the target at 0 for 30 ms; both gains
    // fall in ~5 ms and rise back (input ~0.9 s, shimmer ~2.5 s, squared: a slow bloom). Returns
    // the input gain; swShGain() the shimmer's. At 1 and not ducking: settles exactly to 1.
    float swellStep()
    {
        const bool duck = swHold_ > 0;
        if (duck) --swHold_;
        if (duck) { swIn_ += swFall_ * (0.0f - swIn_); swSh_ += swFall_ * (0.0f - swSh_); }
        else
        {
            if (swIn_ < 1.0f) { swIn_ += swRiseIn_ * (1.0f - swIn_); if (swIn_ > 0.9999f) swIn_ = 1.0f; }
            if (swSh_ < 1.0f) { swSh_ += swRiseSh_ * (1.0f - swSh_); if (swSh_ > 0.9999f) swSh_ = 1.0f; }
        }
        return swIn_ * swIn_;
    }
    float swShGain() const { return swSh_ * swSh_; }

    DelayLine pre_[2];
    Allpass diff_[2][4], bloom_[2][2];
    DelayLine line_[8];
    OctaveUp shift_;
    OnePoleHP shHp_;
    OnePoleLP shLp_;
    float sr_ = 44100.0f;
    static constexpr float kTick = 128.0f;   // samples between set() calls
    float base_[8] = {}, len_[8] = {}, lenT_[8] = {}, gain_[8] = {}, lp_[8] = {};
    float lenCur_[8] = {}, lenInc_[8] = {};   // per-sample ramp towards len_
    float gLen_[8] = {}, gPow_[8] = {}, gRt_ = 0.0f, dampFc_ = 0.0f, dampExp_ = 0.0f;   // 1.12.2 caches
    bool gValid_ = false, dampValid_ = false;
    bool steady_ = false;
    float dampA_ = 1.0f, pd_ = 1.0f, pdT_ = 1.0f, bloom_g_ = 0.5f, bloomMix_ = 0.0f;
    float shim_ = 0.0f, shimFb_ = 0.0f, inGain_ = 1.0f, modDepth_ = 6.0f, mod_ = 0.0f, modInc_ = 0.0f;
    // 1.8 Lush state
    Allpass lap_[8];
    LushShift lshift_;
    OnePoleLP lPre_[2];
    float lInc_[8] = {}, lDepth_[8] = {}, lPh_[8] = {};
    float lushT_ = 0.0f, lushCur_ = 0.0f, lushInc_ = 0.0f;
    int interval_ = 0;
    bool lushOn_ = false, lushSnap_ = true, ratioSet_ = false;
    // 1.32 shimmer extensions (Nebula)
    OctaveUp shift2_;
    LushShift lshift2_;
    ReverseShift rev_[2];
    int cIv_ = 0;
    float extRatio_ = 0.0f, bl_ = 0.0f, blT_ = 0.0f, revX_ = 0.0f, revT_ = 0.0f, xStep_ = 0.0f, blCoef_ = 0.0f;
    float swIn_ = 1.0f, swSh_ = 1.0f, swFall_ = 0.0f, swRiseIn_ = 0.0f, swRiseSh_ = 0.0f;
    int swHold_ = 0, swHoldLen_ = 1323;
    bool swellOn_ = false, extOn_ = false;
    // 1.66 Vast (Nebula)
    static constexpr float kVastScale = 2.4f;
    static constexpr float kVastLog2 = 1.26303441f;   // log2(2.4)
    Allpass vap_[8];
    float vastT_ = 0.0f, vastCur_ = 0.0f, vastStep_ = 0.0f, vastGain_ = 1.0f;
    bool vastOn_ = false, vastSnap_ = true, vastReady_ = false;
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
                for (int k = 0; k < n; ++k) acc[k] += h * xs[k];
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
                for (int k = 0; k < n; ++k) acc[k] += h * vs[k];
            }
            for (int k = 0; k < n; ++k)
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
