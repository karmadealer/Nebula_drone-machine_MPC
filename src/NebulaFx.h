// NebulaFx.h - Nebula's own DSP building blocks (oscillator morph, ensemble, delay,
// shimmer reverb with freeze, output limiter). Original code by KD for Nebula.
//
// SPDX-License-Identifier: MIT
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

#ifndef NEBULA_FX_H
#define NEBULA_FX_H

#include "dsp/math.h"
#include "dsp/delay_line.h"
#include "dsp/onepole.h"
#include "dsp/oscillator.h"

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

// Sine of 2*pi*p for p in [0, 2) without floor(): parabola + one refinement (~0.1 % error).
inline float sin01(float p)
{
    if (p >= 1.0f) p -= 1.0f;
    const float x = 1.0f - 2.0f * p;                  // 1..-1
    float y = 4.0f * x * (1.0f - std::fabs(x));
    y = 0.225f * (y * std::fabs(y) - y) + y;
    return y;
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

private:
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
    }
    void reset() { dl_[0].reset(); dl_[1].reset(); }
    // mix, depth 0..1. In place.
    void process(float& l, float& r, float mix, float depth)
    {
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
    DelayLine dl_[2];
    float sr_ = 44100.0f, ps_ = 0.0f, pf_ = 0.0f, slowInc_ = 0.0f, fastInc_ = 0.0f;
    float tl_[3] = {485, 485, 485}, tr_[3] = {485, 485, 485};
    int ctl_ = 0;
};

// ---------------------------------------------------------------------------
// StereoDelay: filtered feedback with a little cross-feed for width. Max 2 s.
// ---------------------------------------------------------------------------
class StereoDelay
{
public:
    void prepare(double sr)
    {
        sr_ = sr;
        const int n = (int)(2.05 * sr) + 4;
        dl_[0].prepare(n); dl_[1].prepare(n);
        hpL_.setCutoff(70.0f, sr); hpR_.setCutoff(70.0f, sr);
        timeCoef_ = onePoleCoeff(250.0f, sr);
        fbCoef_ = onePoleCoeff(5.0f, sr);
    }
    void reset() { dl_[0].reset(); dl_[1].reset(); lpL_.reset(); lpR_.reset(); hpL_.reset(); hpR_.reset(); fbSnap_ = true; }
    void snapTime(float samples) { time_ = samples; }
    // Per block: delay time in samples, feedback 0..0.95, tone Hz, mix 0..1.
    // glideFb: feedback glides ~5 ms (Phase 5 modulation); otherwise it steps as in 1.4.0.
    void set(float samples, float fb, float toneHz, bool glideFb = false)
    {
        target_ = clamp(samples, 1.0f, (float)(2.0 * sr_));
        fb_ = clamp(fb, 0.0f, 0.95f);
        if (fbSnap_ || !glideFb) { fbCur_ = fb_; fbSnap_ = false; }
        lpL_.setCutoff(toneHz, sr_); lpR_.setCutoff(toneHz, sr_);
    }
    void process(float& l, float& r, float mix)
    {
        time_ += timeCoef_ * (target_ - time_);
        // Feedback glides (~5 ms) so the Phase 5 mod matrix never steps it; exact when steady.
        if (fbCur_ != fb_) { fbCur_ += fbCoef_ * (fb_ - fbCur_); if (std::fabs(fb_ - fbCur_) < 1.0e-6f) fbCur_ = fb_; }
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
    DelayLine dl_[2];
    OnePoleLP lpL_, lpR_;
    OnePoleHP hpL_, hpR_;
    double sr_ = 44100.0;
    float time_ = 1000.0f, target_ = 1000.0f, fb_ = 0.0f, timeCoef_ = 0.001f;
    float fbCur_ = 0.0f, fbCoef_ = 0.01f;
    bool fbSnap_ = true;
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
// Octave-up pitch shifter: two crossfaded read heads sweeping a short window.
// ---------------------------------------------------------------------------
class OctaveUp
{
public:
    void prepare() { d_.prepare(kWin + 8); }
    void reset() { d_.reset(); ph_ = 0.0f; }
    float process(float x)
    {
        d_.write(x);
        float p2 = ph_ + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        const float a = d_.readLinear(1.0f + kWin * (1.0f - ph_));
        const float b = d_.readLinear(1.0f + kWin * (1.0f - p2));
        const float wa = sin01(ph_ * 0.5f), wb = sin01(p2 * 0.5f);   // sin(pi*ph): 0 at the jumps
        ph_ += 1.0f / kWin; if (ph_ >= 1.0f) ph_ -= 1.0f;
        return (a * wa * wa + b * wb * wb);
    }
private:
    static constexpr float kWin = 2048.0f;
    DelayLine d_;
    float ph_ = 0.0f;
};

// ---------------------------------------------------------------------------
// Shimmer reverb: pre-delay -> diffusion (+ Bloom) -> 8-line FDN, octave-up shimmer
// fed back into the input, and Freeze (input muted, loop made lossless).
// ---------------------------------------------------------------------------
class ShimmerReverb
{
public:
    void prepare(double sr)
    {
        sr_ = (float)sr;
        const float k = sr_ / 44100.0f;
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
            line_[i].prepare((int)(base_[i] * 2.0f) + 64);
        }
        shift_.prepare();
        shHp_.setCutoff(350.0f, sr); shLp_.setCutoff(5500.0f, sr);
        modInc_ = 0.31f / sr_;
        reset();
    }
    void reset()
    {
        for (auto& d : pre_) d.reset();
        for (auto& c : diff_) for (auto& a : c) a.reset();
        for (auto& c : bloom_) for (auto& a : c) a.reset();
        for (int i = 0; i < 8; ++i) { line_[i].reset(); lp_[i] = 0.0f; len_[i] = lenCur_[i] = lenT_[i]; lenInc_[i] = 0.0f; }
        shift_.reset(); shHp_.reset(); shLp_.reset();
        shimFb_ = 0.0f;
        pd_ = pdT_;
    }
    // Called every kTick samples (Nebula's 128-sample FX grid). size/damp/bloom/shimmer/freeze
    // in 0..1, preMs 0..250. Line lengths glide per call and are ramped sample by sample in
    // process(), so a Rev Size change (or the Space / Dream macros) never steps a delay tap.
    void set(float size, float preMs, float damp, float bloom, float shimmer, float freeze)
    {
        const float scale = 0.5f + 1.5f * size;
        const float rt = 1.2f + 28.0f * size * size;          // seconds
        for (int i = 0; i < 8; ++i)
        {
            lenT_[i] = std::round(base_[i] * scale);           // integer target: exact readInt when steady
            len_[i] += 0.02f * (lenT_[i] - len_[i]);          // slow glide (per block)
            if (std::fabs(lenT_[i] - len_[i]) < 0.01f) len_[i] = lenT_[i];
            const float d = len_[i] - lenCur_[i];
            if (std::fabs(d) < 1.0e-3f) { lenCur_[i] = len_[i]; lenInc_[i] = 0.0f; }
            else lenInc_[i] = d * (1.0f / kTick);
            const float g = std::pow(10.0f, -3.0f * len_[i] / (rt * sr_));
            gain_[i] = g + (1.0f - g) * freeze;               // freeze: lossless loop
        }
        const float fc = 18000.0f * (1.0f - 0.92f * damp);
        const float a = 1.0f - std::exp(-kTwoPi * fc / sr_);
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
        pre_[0].write(inL + shimFb_); pre_[1].write(inR + shimFb_);
        float x[2];
        if (steady_) { x[0] = pre_[0].readInt((int)pd_); x[1] = pre_[1].readInt((int)pd_); }
        else
        {
            pd_ += 0.0005f * (pdT_ - pd_);
            if (std::fabs(pdT_ - pd_) < 0.01f) pd_ = pdT_;
            x[0] = pre_[0].readLinear(pd_); x[1] = pre_[1].readLinear(pd_);
        }
        const bool bloomOn = bloomMix_ > 0.001f;
        for (int c = 0; c < 2; ++c)
        {
            float v = x[c];
            for (int i = 0; i < 4; ++i) v = diff_[c][i].process(v, 0.62f);
            if (bloomOn)
            {
                const float b = bloom_[c][1].process(bloom_[c][0].process(v, bloom_g_), bloom_g_);
                v += bloomMix_ * (b - v);
            }
            x[c] = v * inGain_;
        }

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
        float s = shift_.process(shHp_.process(0.5f * (wl + wr)));
        s = shLp_.process(s) * shim_;
        shimFb_ = fbLimit(s, 0.5f);
    }

private:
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
    bool steady_ = false;
    float dampA_ = 1.0f, pd_ = 1.0f, pdT_ = 1.0f, bloom_g_ = 0.5f, bloomMix_ = 0.0f;
    float shim_ = 0.0f, shimFb_ = 0.0f, inGain_ = 1.0f, modDepth_ = 6.0f, mod_ = 0.0f, modInc_ = 0.0f;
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
