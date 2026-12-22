// NebulaReverb.h - the shimmer reverb of Nebula and Nebula FX, with its allpasses and pitch shifters.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original code by KD for Nebula.
//
//   pre-delay -> diffusion (4 allpasses, + Bloom) -> 8-line feedback delay network (Householder matrix), a shimmer
//   (pitch shifter) fed back into the input, and Freeze (input muted, loop made lossless).
//   Rev Mode: Classic, Lush (every line modulated, an allpass in each) and Vast (2.4x longer lines, a second allpass).
//
// 1.82 (CPU; moved out of NebulaFx.h, the same output bit for bit): the reverb works on runs of up to 128 samples,
// stage by stage, instead of sample by sample through the whole loop. It can, because every line of the network is
// longer than a run (setRun() makes the run shorter where one is not): what the lines give for the whole run was
// written before it. So do the wet output and the shimmer, which come from the lines alone; then the pre-delay and the
// diffusion, then the lines take their input. Every stage does the operations of the per-sample loop, in the same order
// for each of its values; the stages without feedback inside the run are plain loops the compiler vectorises.
// tests/shimbench.cpp compares it with the per-sample reverb of an older version, sample for sample.
#ifndef NEBULA_REVERB_H
#define NEBULA_REVERB_H

#include "NebulaFx.h"
#include "NebulaRunLine.h"
#include "NebulaSimd.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nebula {

// fbLimit() over a run: nearly every run stays below the knee.
inline void fbLimitRun(float* __restrict x, int m, float lim)
{
    const float t = 0.5f * lim;
    int over = 0;
    NEBULA_VEC for (int k = 0; k < m; ++k) over |= (int)!(std::fabs(x[k]) <= t);
    if (over) NEBULA_VEC for (int k = 0; k < m; ++k) x[k] = fbLimit(x[k], lim);
}

// ---------------------------------------------------------------------------
// Schroeder allpass.
// ---------------------------------------------------------------------------
class Allpass
{
public:
    void prepare(int len) { len_ = len; d_.prepare(len + 1); }
    void reset() { d_.reset(); }
    void run(float* x, float g, int m) { d_.allpass(x, m, len_, g); }   // in place
private:
    RunLine d_;
    int len_ = 1;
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

// The two heads of OctaveUp and ReverseShift, half a cycle apart, each under a sin^2 window (0 where it jumps):
// d1 / d2 = their delays, p1 / p2 = their phases.
inline void twoHeads(const RunLine& line, const float* d1, const float* d2, const float* p1, const float* p2, float* __restrict y, int m)
{
    float a[kRunMax], b[kRunMax];
    line.readHead(d1, 1 - m, a, m);
    line.readHead(d2, 1 - m, b, m);
    NEBULA_VEC for (int k = 0; k < m; ++k)
    {
        const float wa = sin01h(p1[k] * 0.5f), wb = sin01h(p2[k] * 0.5f);
        y[k] = a[k] * wa * wa + b[k] * wb * wb;
    }
}

// ---------------------------------------------------------------------------
// Octave-up pitch shifter: two crossfaded read heads sweeping a short window.
// 1.32: any ratio (setRatio: the heads sweep at (ratio - 1) samples per sample; below 1 the delay
// grows). The default sweep 1 / kWin is the octave of 1.31 and before, the same value bit for bit;
// a ratio change keeps the delay continuous (only the sweep speed changes): no click.
// ph stays in [0, 1] (ph + 1 can round to exactly 1), so both delays lie in [1, kWin + 1], inside the line.
// Every shifter: run() = m samples, x and y apart; process() = one.
// ---------------------------------------------------------------------------
class OctaveUp
{
public:
    void prepare() { d_.prepare((int)kWin + 8, kRunMax); }
    void reset() { d_.reset(); ph_ = 0.0f; }
    void setRatio(float r) { inc_ = (r - 1.0f) / kWin; }
    void run(const float* x, float* y, int m)
    {
        d_.write(x, m);
        float p1[kRunMax], p2[kRunMax], d1[kRunMax], d2[kRunMax];
        for (int k = 0; k < m; ++k)
        {
            p1[k] = ph_;
            ph_ += inc_; if (ph_ >= 1.0f) ph_ -= 1.0f; else if (ph_ < 0.0f) ph_ += 1.0f;
        }
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            float q = p1[k] + 0.5f; q = q >= 1.0f ? q - 1.0f : q;
            p2[k] = q;
            d1[k] = 1.0f + kWin * (1.0f - p1[k]);
            d2[k] = 1.0f + kWin * (1.0f - q);
        }
        twoHeads(d_, d1, d2, p1, p2, y, m);
    }
    float process(float x) { float y; run(&x, &y, 1); return y; }
private:
    static constexpr float kWin = 2048.0f;
    RunLine d_;
    float ph_ = 0.0f, inc_ = 1.0f / kWin;
};

// ---------------------------------------------------------------------------
// 1.32 ReverseShift: the shimmer read backwards. Two heads half a grain apart start at the newest
// sample and read towards the past at `ratio` x real time (the delay grows by 1 + ratio samples per
// sample), each under a sin^2 window (the two windows sum to 1). Each grain plays the last span /
// (1 + ratio) samples backwards and pitched by the ratio: a reverse cascade. span = 0.5 s; the
// line is allocated in prepare(). The delay is continuous when the ratio changes.
// inc > 0 keeps ph in [0, 1), so the delays lie in [1, span + 1], inside the line.
// ---------------------------------------------------------------------------
class ReverseShift
{
public:
    void prepare(double sr)
    {
        span_ = (float)(0.5 * sr);
        d_.prepare((int)span_ + 8, kRunMax);
        reset();
    }
    void reset() { d_.reset(); ph_ = 0.0f; }
    void setRatio(float r) { inc_ = (1.0f + r) / span_; }
    void run(const float* x, float* y, int m)
    {
        d_.write(x, m);
        float p1[kRunMax], p2[kRunMax], d1[kRunMax], d2[kRunMax];
        const float span = span_;
        for (int k = 0; k < m; ++k) { p1[k] = ph_; ph_ += inc_; if (ph_ >= 1.0f) ph_ -= 1.0f; }
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            float q = p1[k] + 0.5f; q = q >= 1.0f ? q - 1.0f : q;
            p2[k] = q;
            d1[k] = 1.0f + span * p1[k];
            d2[k] = 1.0f + span * q;
        }
        twoHeads(d_, d1, d2, p1, p2, y, m);
    }
    float process(float x) { float y; run(&x, &y, 1); return y; }
private:
    RunLine d_;
    float span_ = 22050.0f, ph_ = 0.0f, inc_ = 3.0f / 22050.0f;
};

// ---------------------------------------------------------------------------
// LushShift (1.8): 4 read heads, each with its own window length (61/71/79/89 ms, jittered
// +-12 % per grain by a fixed-seed PRNG, so the grain pattern never repeats exactly and no
// fixed grain rate is heard as a metallic buzz). Each head sweeps its delay at (ratio - 1)
// samples per sample; the jumps happen where its sin^2 window is 0. Output = window-weighted
// average of the heads (unity gain, never above the largest head). The delay is continuous
// when the ratio changes (only the sweep speed changes), so Shim Interval steps never click.
// Each ph stays in [0, 1] and each window below 1.12 x 89 ms, so the delays lie in
// [1, win + 1] inside the line (0.105 s + 8).
// ---------------------------------------------------------------------------
class LushShift
{
public:
    void prepare(double sr)
    {
        static const float ms[kHeads] = {61.0f, 71.0f, 79.0f, 89.0f};
        for (int i = 0; i < kHeads; ++i) base_[i] = ms[i] * 0.001f * (float)sr;
        d_.prepare((int)(0.105 * sr) + 8, kRunMax);   // 89 ms * 1.12 + margin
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
    void run(const float* x, float* __restrict y, int m)
    {
        d_.write(x, m);
        for (int o = 0; o < m; )
        {
            // The phases up to the next new grain of any head (its window length changes there; the heads share one
            // random generator, so new grains keep their order in time).
            float ph[kHeads][kRunMax], win[kHeads];
            for (int i = 0; i < kHeads; ++i) win[i] = win_[i];
            int s = 0;
            for (bool grain = false; o + s < m && !grain; ++s)
                for (int i = 0; i < kHeads; ++i)
                {
                    ph[i][s] = ph_[i];
                    ph_[i] += inc_[i];
                    if (ph_[i] >= 1.0f)     { ph_[i] -= 1.0f; newGrain(i); grain = true; }
                    else if (ph_[i] < 0.0f) { ph_[i] += 1.0f; newGrain(i); grain = true; }
                }
            float num[kRunMax], den[kRunMax];
            NEBULA_VEC for (int k = 0; k < s; ++k) num[k] = den[k] = 0.0f;
            for (int i = 0; i < kHeads; ++i)
            {
                float d[kRunMax], v[kRunMax];
                const float wn = win[i];
                const float* __restrict p = ph[i];
                NEBULA_VEC for (int k = 0; k < s; ++k) d[k] = 1.0f + wn * (1.0f - p[k]);
                d_.readHead(d, 1 - m + o, v, s);
                NEBULA_VEC for (int k = 0; k < s; ++k)
                {
                    float w = sin01h(p[k] * 0.5f); w *= w;   // sin^2(pi*ph)
                    num[k] += w * v[k];
                    den[k] += w;
                }
            }
            NEBULA_VEC for (int k = 0; k < s; ++k) y[o + k] = num[k] / (den[k] > 0.6f ? den[k] : 0.6f);
            o += s;
        }
    }
    float process(float x) { float y; run(&x, &y, 1); return y; }
private:
    static constexpr int kHeads = 4;
    void newGrain(int i)
    {
        win_[i] = base_[i] * (0.88f + 0.24f * rng_.nextFloat());
        inc_[i] = (ratio_ - 1.0f) / win_[i];
    }
    RunLine d_;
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
        for (auto& p : pre_) p.prepare((int)(0.26 * sr) + 4, kRunMax);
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
    // run(), so a Rev Size change (or the Space / Dream macros) never steps a delay tap.
    void set(float size, float preMs, float damp, float bloom, float shimmer, float freeze)
    {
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
            lenT_[i] = std::round(base_[i] * scale);           // a whole number: no interpolation when steady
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
        bloom_g_ = 0.45f + 0.3f * bloom; bloomMix_ = bloom;
        shim_ = clamp(shimmer, 0.0f, 1.0f) * 0.45f * (1.0f - freeze);   // hard limit on shimmer feedback
        inGain_ = 1.0f - freeze;
        modDepth_ = 6.0f * (1.0f - freeze);
        setRun();
    }
    // The wet signal of m samples (any number; no set*() call in between). wl / wr are other buffers than inL / inR.
    void run(const float* inL, const float* inR, float* wl, float* wr, int m)
    {
        for (int o = 0; o < m; )
        {
            const int s = std::min(m - o, runMax_);
            piece(inL + o, inR + o, wl + o, wr + o, s);
            o += s;
        }
    }

private:
    // The longest run in which no line reads what the run itself writes: the shortest line, on its way to its new
    // length, less the deepest modulation. kRunMax at any usual rate; a run of one sample always works.
    void setRun()
    {
        float lo = lenCur_[0], dep = 0.0f;
        for (int i = 0; i < 8; ++i) { lo = std::min(lo, std::min(lenCur_[i], len_[i])); dep = std::max(dep, lDepth_[i]); }
        lo -= modDepth_ + modDepth_ * (1.0f / 6.0f) * (1.0f + vastCur_) * dep;
        runMax_ = clamp((int)lo - 2, 1, kRunMax);
    }

    void piece(const float* inL, const float* inR, float* wl, float* wr, int m)
    {
        // 1.32 Swell: the gains of the input and of the shimmer.
        float gIn[kRunMax], gSh[kRunMax];
        const bool swell = swellOn_ || swIn_ < 1.0f || swSh_ < 1.0f;
        if (swell)
            for (int k = 0; k < m; ++k)
            {
                gIn[k] = swellOn_ || swIn_ < 1.0f || swSh_ < 1.0f ? swellStep() : 1.0f;
                gSh[k] = swSh_ * swSh_;
            }

        // The amount of Lush of each sample (a crossfade of ~100 ms after a switch).
        const bool lush = lushOn_;
        float amt[kRunMax];
        if (lush)
            for (int k = 0; k < m; ++k)
            {
                amt[k] = lushCur_;
                if (lushInc_ == 0.0f) continue;
                lushCur_ += lushInc_;
                if ((lushInc_ > 0.0f && lushCur_ >= lushT_) || (lushInc_ < 0.0f && lushCur_ <= lushT_))
                { lushCur_ = lushT_; lushInc_ = 0.0f; }
            }

        // What the lines give: read, damping, the allpasses of Lush and Vast, the decay gain.
        float o[8][kRunMax], sum[kRunMax];
        readLines(o, amt, lush, m);
        damp(o, m);
        NEBULA_VEC for (int k = 0; k < m; ++k) sum[k] = 0.0f;
        for (int i = 0; i < 8; ++i)
        {
            float* __restrict v = o[i];
            if (lush)
            {
                float t[kRunMax];
                std::memcpy(t, v, sizeof(float) * (size_t)m);
                lap_[i].run(t, 0.45f, m);
                NEBULA_VEC for (int k = 0; k < m; ++k) v[k] += amt[k] * (t[k] - v[k]);              // in-loop diffusion (lossless at 1)
                if (vastOn_)   // 1.66 Vast (lossless at 1; x amt: gone with Lush)
                {
                    std::memcpy(t, v, sizeof(float) * (size_t)m);
                    vap_[i].run(t, 0.5f, m);
                    const float vc = vastCur_;
                    NEBULA_VEC for (int k = 0; k < m; ++k) v[k] += amt[k] * vc * (t[k] - v[k]);
                }
            }
            const float g = gain_[i];
            NEBULA_VEC for (int k = 0; k < m; ++k) { v[k] = v[k] * g; sum[k] += v[k]; }
        }
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            sum[k] *= 0.25f;                                       // Householder: y = o - 2/N * sum
            wl[k] = 0.35f * (o[0][k] - o[2][k] + o[4][k] - o[6][k]);
            wr[k] = 0.35f * (o[1][k] - o[3][k] + o[5][k] - o[7][k]);
        }

        // The shimmer of this run enters the pre-delay one sample later.
        float fb[kRunMax + 1];
        fb[0] = shimFb_;
        if (shim_ > 0.0f) shimmer(wl, wr, lush ? amt : nullptr, swell ? gSh : nullptr, fb + 1, m);
        else for (int k = 1; k <= m; ++k) fb[k] = 0.0f;
        shimFb_ = fb[m];

        float x[2][kRunMax];
        const float* in[2] = {inL, inR};
        for (int c = 0; c < 2; ++c)
        {
            const float* __restrict s = in[c]; float* __restrict xx = x[c];
            if (swell) NEBULA_VEC for (int k = 0; k < m; ++k) { const float v = s[k] * gIn[k]; xx[k] = v + fb[k]; }
            else NEBULA_VEC for (int k = 0; k < m; ++k) xx[k] = s[k] + fb[k];
        }
        input(x, m);

        for (int i = 0; i < 8; ++i)
        {
            float t[kRunMax];
            const float* __restrict xi = x[i & 1]; const float* __restrict v = o[i];
            const float sgn = (i & 2) ? -1.0f : 1.0f;
            NEBULA_VEC for (int k = 0; k < m; ++k) t[k] = v[k] - sum[k] + sgn * xi[k];
            fbLimitRun(t, m, 3.0f);
            line_[i].write(t, m);
        }
        if (vastOn_)   // 1.66 Vast: its level
        {
            const float g = vastGain_;
            NEBULA_VEC for (int k = 0; k < m; ++k) { wl[k] *= g; wr[k] *= g; }
        }
    }

    // The 8 line outputs. Classic modulates lines 1, 3, 4 and 6; Lush every line at its own slow rate, blended in by
    // amt (1.66 Vast: 1 + vastCur_ times as deep). The lengths ramp sample by sample while they glide.
    void readLines(float (*o)[kRunMax], const float* amt, bool lush, int m)
    {
        float mod[2][kRunMax], zero[kRunMax], ph[kRunMax];
        for (int k = 0; k < m; ++k) { ph[k] = mod_; mod_ += modInc_; if (mod_ >= 1.0f) mod_ -= 1.0f; zero[k] = 0.0f; }
        const float md = modDepth_;
        NEBULA_VEC for (int k = 0; k < m; ++k) { mod[0][k] = sin01(ph[k]) * md; mod[1][k] = sin01(ph[k] + 0.37f) * md; }

        float ld[kRunMax], lfo[8][kRunMax];
        if (lush)
        {
            const float vm = 1.0f + vastCur_;
            NEBULA_VEC for (int k = 0; k < m; ++k) ld[k] = amt[k] * md * (1.0f / 6.0f);       // 0 while frozen, like Classic
            if (vastOn_) NEBULA_VEC for (int k = 0; k < m; ++k) ld[k] *= vm;
            for (int at = 0; at < m; at += kPhaseRunMax)
            {
                float* p[8]; float* out[8];
                for (int i = 0; i < 8; ++i) { p[i] = &lPh_[i]; out[i] = lfo[i] + at; }
                phaseRun(p, lInc_, out, 8, std::min(m - at, kPhaseRunMax));
            }
        }
        for (int i = 0; i < 8; ++i)
        {
            const float* __restrict cm = (i == 1 || i == 6) ? mod[0] : ((i == 3 || i == 4) ? mod[1] : zero);
            const bool still = lenInc_[i] == 0.0f;
            if (still && !lush && cm == zero) { line_[i].read(lenCur_[i], 0, o[i], m); continue; }
            float D[kRunMax];
            if (lush)
            {
                const float dp = lDepth_[i];
                const float* __restrict lp = lfo[i];
                NEBULA_VEC for (int k = 0; k < m; ++k)
                {
                    const float ca = 1.0f - amt[k];
                    D[k] = ca * cm[k] + ld[k] * dp * sin01(lp[k]);
                }
            }
            else NEBULA_VEC for (int k = 0; k < m; ++k) D[k] = cm[k];
            if (still) { const float L = lenCur_[i]; NEBULA_VEC for (int k = 0; k < m; ++k) D[k] = L + D[k]; }
            else for (int k = 0; k < m; ++k) { D[k] = lenCur_[i] + D[k]; lenCur_[i] += lenInc_[i]; }
            line_[i].read(D, 0, o[i], m);
        }
    }

    // The damping low-pass of the 8 lines, in place: lp = flushDenormal(lp + A (y - lp)). Four lines a vector
    // register, two registers side by side (a one-pole waits for its own last value).
    void damp(float (*o)[kRunMax], int m)
    {
        const float A = dampA_;
        int k = 0;
#if NEBULA_SIMD
        F4 s0 = f4load(lp_), s1 = f4load(lp_ + 4);
        const F4 tiny = f4splat(1.0e-15f);
        auto step = [&](F4 s, F4 y) { s = s + A * (y - s); return (F4)((I4)s & ~(I4)(f4abs(s) < tiny)); };
        for (; k + 4 <= m; k += 4)
        {
            F4 a[4], b[4];
            for (int i = 0; i < 4; ++i) { a[i] = f4load(o[i] + k); b[i] = f4load(o[4 + i] + k); }
            f4transpose(a[0], a[1], a[2], a[3]); f4transpose(b[0], b[1], b[2], b[3]);
            for (int j = 0; j < 4; ++j) { s0 = step(s0, a[j]); s1 = step(s1, b[j]); a[j] = s0; b[j] = s1; }
            f4transpose(a[0], a[1], a[2], a[3]); f4transpose(b[0], b[1], b[2], b[3]);
            for (int i = 0; i < 4; ++i) { f4store(o[i] + k, a[i]); f4store(o[4 + i] + k, b[i]); }
        }
        f4store(lp_, s0); f4store(lp_ + 4, s1);
#endif
        for (int i = 0; i < 8; i += 2)
        {
            float u = lp_[i], v = lp_[i + 1];
            float* __restrict yu = o[i]; float* __restrict yv = o[i + 1];
            for (int j = k; j < m; ++j)
            {
                u = flushDenormal(u + A * (yu[j] - u)); v = flushDenormal(v + A * (yv[j] - v));
                yu[j] = u; yv[j] = v;
            }
            lp_[i] = u; lp_[i + 1] = v;
        }
    }

    // Pre-delay, input diffusion (+ Bloom) and Freeze's input gain, both channels in place.
    void input(float (*x)[kRunMax], int m)
    {
        for (int c = 0; c < 2; ++c) pre_[c].write(x[c], m);
        if (pd_ == pdT_) for (int c = 0; c < 2; ++c) pre_[c].read(pd_, 1 - m, x[c], m);
        else
        {
            float d[kRunMax];
            for (int k = 0; k < m; ++k)
            {
                pd_ += 0.0005f * (pdT_ - pd_);
                if (std::fabs(pdT_ - pd_) < 0.01f) pd_ = pdT_;
                d[k] = pd_;
            }
            for (int c = 0; c < 2; ++c) pre_[c].read(d, 1 - m, x[c], m);
        }
        for (int c = 0; c < 2; ++c)
        {
            float* __restrict v = x[c];
            for (int i = 0; i < 4; ++i) diff_[c][i].run(v, 0.62f, m);
            if (bloomMix_ > 0.001f)
            {
                float b[kRunMax];
                std::memcpy(b, v, sizeof(float) * (size_t)m);
                bloom_[c][0].run(b, bloom_g_, m);
                bloom_[c][1].run(b, bloom_g_, m);
                const float mix = bloomMix_;
                NEBULA_VEC for (int k = 0; k < m; ++k) v[k] += mix * (b[k] - v[k]);
            }
            const float g = inGain_;
            NEBULA_VEC for (int k = 0; k < m; ++k) v[k] = v[k] * g;
        }
    }

    // sh over the stretches of the run where gate > 0 (elsewhere the shifter stands still and y is left alone).
    template <class S>
    static void runWhere(const float* gate, S& sh, const float* x, float* y, int m)
    {
        for (int k = 0; k < m; )
        {
            if (!(gate[k] > 0.0f)) { ++k; continue; }
            int e = k + 1;
            while (e < m && gate[e] > 0.0f) ++e;
            sh.run(x + k, y + k, e - k);
            k = e;
        }
    }

    // The shimmer: the tail, band-limited, shifted, soft-limited; fb = what goes back into the input. Lush (amt not
    // null) shifts with LushShift behind a pre-shift low-pass, crossfaded from Classic's shifter while amt < 1.
    // gSh = Swell's gain (null = 1).
    void shimmer(const float* wl, const float* wr, const float* amt, const float* gSh, float* fb, int m)
    {
        float h[kRunMax], hp[kRunMax], s[kRunMax];
        for (int k = 0; k < m; ++k) h[k] = shHp_.process(0.5f * (wl[k] + wr[k]));
        const float* src = h;
        if (amt)
        {
            for (int k = 0; k < m; ++k) hp[k] = lPre_[1].process(lPre_[0].process(h[k]));
            src = hp;
            lshift_.run(src, s, m);
        }
        else shift_.run(src, s, m);
        if (extOn_) shimExt(src, s, amt != nullptr, m);
        if (amt)
        {
            float from[kRunMax], c[kRunMax];
            bool fade = false;
            for (int k = 0; k < m; ++k) { from[k] = amt[k] < 1.0f ? 1.0f : 0.0f; fade = fade || amt[k] < 1.0f; }
            if (fade)
            {
                runWhere(from, shift_, h, c, m);
                NEBULA_VEC for (int k = 0; k < m; ++k) if (amt[k] < 1.0f) s[k] = c[k] + amt[k] * (s[k] - c[k]);
            }
        }
        for (int k = 0; k < m; ++k)
        {
            float v = shLp_.process(s[k]) * shim_;
            if (gSh) v *= gSh[k];
            fb[k] = v;
        }
        fbLimitRun(fb, m, 0.5f);
    }

    // 1.32: Blend and Reverse on the shimmer voice s (from the main shifter, input h), in place.
    void shimExt(const float* h, float* s, bool lush, int m)
    {
        float b[kRunMax], x[kRunMax], both[kRunMax], t[kRunMax], r[kRunMax], q[kRunMax];
        for (int k = 0; k < m; ++k)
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
            b[k] = bl_; x[k] = revX_; both[k] = revX_ > 0.0f ? bl_ : 0.0f;
        }
        if (bl_ == 0.0f && revX_ == 0.0f && blT_ == 0.0f && revT_ == 0.0f) extOn_ = false;
        if (lush) runWhere(b, lshift2_, h, t, m); else runWhere(b, shift2_, h, t, m);
        runWhere(x, rev_[0], h, r, m);
        runWhere(both, rev_[1], h, q, m);
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            float out = s[k];
            if (b[k] > 0.0f) out = out * (1.0f - 0.3f * b[k]) + 0.7f * b[k] * t[k];
            if (x[k] > 0.0f)
            {
                float v = r[k];
                if (b[k] > 0.0f) v = v * (1.0f - 0.3f * b[k]) + 0.7f * b[k] * q[k];
                out += x[k] * (v - out);
            }
            s[k] = out;
        }
    }

    // 1.32 Swell, per sample: a note (swellTrigger) holds the target at 0 for 30 ms; both gains
    // fall in ~5 ms and rise back (input ~0.9 s, shimmer ~2.5 s, squared: a slow bloom). Returns
    // the input gain; the shimmer's is swSh_ squared. At 1 and not ducking: settles exactly to 1.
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

    void resetLush()
    {
        for (auto& a : lap_) a.reset();
        for (int i = 0; i < 8; ++i) lPh_[i] = (float)i * 0.125f;
        lshift_.reset(); lPre_[0].reset(); lPre_[1].reset();
    }

    int runMax_ = 1;                          // samples a run may have (setRun())
    RunLine pre_[2];
    Allpass diff_[2][4], bloom_[2][2];
    RunLine line_[8];
    OctaveUp shift_;
    OnePoleHP shHp_;
    OnePoleLP shLp_;
    float sr_ = 44100.0f;
    static constexpr float kTick = 128.0f;   // samples between set() calls
    float base_[8] = {}, len_[8] = {}, lenT_[8] = {}, gain_[8] = {}, lp_[8] = {};
    float lenCur_[8] = {}, lenInc_[8] = {};   // per-sample ramp towards len_
    float gLen_[8] = {}, gPow_[8] = {}, gRt_ = 0.0f, dampFc_ = 0.0f, dampExp_ = 0.0f;   // 1.12.2 caches
    bool gValid_ = false, dampValid_ = false;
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

} // namespace nebula

#endif // NEBULA_REVERB_H
