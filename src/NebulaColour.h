// Nebula - 1.10 Colour stage: formant filter + tuned resonator bank (Phase 9).
//
// SPDX-License-Identifier: MIT
//
// Sits on the synth bus after Low Cut / Air and before the tape. Nebula skips it entirely while
// both mixes are 0 (the default), so projects and programs without Colour stay bit-exact.
//
// Formant filter: 3 parallel band-pass SVFs (framework dsp/svf.h) per channel, morphing through
//   the vowels A - E - I - O - U (log-frequency interpolation). Formant table: Peterson & Barney
//   (1952), "Control methods used in a study of the vowels", JASA 24(2), average F1-F3 of adult
//   male speakers (public phonetics data). Formant Shift moves all three by +-12 st. Eco runs
//   F1 and F2 only.
// Resonator: 6 feedback comb filters (4 in Eco) on the mono sum, each tuned to one pitch class
//   that is sounding (played notes, both oscillators, Drone Voices; Just / Cosmic tuning
//   included), placed in the octave C3-C4 (130.8-261.6 Hz) so their harmonic series lines up
//   with the drone's partials. A one-pole low-pass in each loop (Reso Bright) darkens the
//   ring; its phase delay at the fundamental is subtracted from the delay length so the comb
//   stays in tune (< 1 ct by design). Feedback is set from Reso Decay (T60) and hard-limited to
//   0.9985; input is power-normalised and the wet sum goes through a soft clip, so it cannot run
//   away. A pitch class that stops sounding has its input closed and rings out; a comb is
//   re-tuned to a new pitch class only after a 60 ms fade (no pitch sweeps through old content).
// Control: tick() on the absolute 32-sample grid (coefficients, smoothing), retune() on the
//   128-sample grid; mixes ramp sample by sample inside a chunk (block-size independent).
#pragma once

#include "dsp/math.h"
#include "dsp/svf.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace nebula {

struct Colour
{
    static constexpr int kCombs = 6, kEcoCombs = 4;
    static constexpr int kFmt = 3, kEcoFmt = 2;
    static constexpr int kBuf = 1024, kMask = kBuf - 1;
    static constexpr int kChunk = 32;
    static constexpr float kBaseHz = 130.8128f;     // C3: comb register is [C3, C4)

    // One pitch-class snapshot on the 128-sample grid (computed by the voice engine).
    struct Tick
    {
        float vowelMod = 0.0f;          // vowel offset from Vowel Move (vowel units; 1.36: + Vowel routes)
        float fmMod = 0.0f, rsMod = 0.0f;   // 1.36: Fmt Mix / Reso Mix routes (added to the mixes, 0 = none)
        int n = 0;                      // number of sounding pitch classes (strongest first)
        float pc[kCombs] = {};          // cents above C, [0, 1200)
    };

    // ---- block settings ---------------------------------------------------------------
    float fmMixT = 0.0f, vowelT = 0.0f, shiftT = 0.0f;   // mix 0..1, vowel 0..4, shift st
    float rsMixT = 0.0f, decayS = 3.0f, bright = 0.5f;
    bool eco = false;
    bool modOn = false;   // 1.36: a route targets Vowel / Fmt Mix / Reso Mix: run the stage at mixes 0

    void prepare(float sr)
    {
        sr_ = sr;
        for (int j = 0; j < kFmt; ++j) { fl_[j].setSampleRate(sr); fr_[j].setSampleRate(sr); }
        mixCoef_ = 1.0f - std::exp(-(float)kChunk / (0.03f * sr));   // ~30 ms
        vCoef_ = 1.0f - std::exp(-(float)kChunk / (0.08f * sr));     // ~80 ms vowel / shift glide
        gStep_ = 1.0f / (0.06f * sr);                                 // 60 ms comb fades
        inStep_ = 1.0f / (0.15f * sr);                                // 150 ms input open / close
        reset();
    }

    void reset()
    {
        fm0_ = fm1_ = rm0_ = rm1_ = 0.0f;
        fmOn_ = rmOn_ = false;
        resetFormant();
        resetCombs();
    }

    // Snap the mixes to their targets (hard reset: start at the stored settings).
    void snap()
    {
        fm0_ = fm1_ = fmMixT; rm0_ = rm1_ = rsMixT;
        if (fm1_ > 0.0f) { resetFormant(); fmOn_ = true; }
        if (rm1_ > 0.0f) { resetCombs(); rmOn_ = true; }
    }

    bool needsRun() const { return fmMixT > 0.0f || fm1_ > 0.0f || rsMixT > 0.0f || rm1_ > 0.0f || modOn; }

    // 32-sample grid.
    void tick(const Tick& t, bool pitchTick)
    {
        // Formant mix and vowel / shift glides.
        fm0_ = fm1_;
        fm1_ = glide(fm1_, t.fmMod != 0.0f ? std::clamp(fmMixT + t.fmMod, 0.0f, 1.0f) : fmMixT);
        if (!fmOn_ && fm1_ > 0.0f)
        {
            resetFormant(); fmOn_ = true;
            vpos_ = std::clamp(vowelT + t.vowelMod, 0.0f, 4.0f); shift_ = shiftT;
            setFormants();
        }
        if (fmOn_ && fm0_ == 0.0f && fm1_ == 0.0f) fmOn_ = false;
        if (fmOn_)
        {
            const float vt = std::clamp(vowelT + t.vowelMod, 0.0f, 4.0f);
            vpos_ += vCoef_ * (vt - vpos_);
            shift_ += vCoef_ * (shiftT - shift_);
            const int nf = eco ? kEcoFmt : kFmt;
            if (std::fabs(vpos_ - setV_) > 1.0e-4f || std::fabs(shift_ - setS_) > 1.0e-3f || nf != nFmt_)
                setFormants();
        }

        // Resonator mix and tuning.
        rm0_ = rm1_;
        rm1_ = glide(rm1_, t.rsMod != 0.0f ? std::clamp(rsMixT + t.rsMod, 0.0f, 1.0f) : rsMixT);
        if (!rmOn_ && rm1_ > 0.0f) { resetCombs(); rmOn_ = true; pitchTick = true; }
        if (rmOn_ && rm0_ == 0.0f && rm1_ == 0.0f) rmOn_ = false;
        if (rmOn_ && pitchTick) retune(t);
    }

    // One sample; ph = position inside the chunk (0..31) for the mix ramps.
    void process(float& l, float& r, int ph)
    {
        const float u = (float)(ph + 1) * (1.0f / kChunk);
        if (fmOn_)
        {
            const float m = fm0_ + (fm1_ - fm0_) * u;
            float yl = 0.0f, yr = 0.0f, lp, bp, hp;
            for (int j = 0; j < nFmt_; ++j)
            {
                fl_[j].processAll(l, lp, bp, hp); yl += fg_[j] * bp;
                fr_[j].processAll(r, lp, bp, hp); yr += fg_[j] * bp;
            }
            l += m * (yl - l);
            r += m * (yr - r);
        }
        if (rmOn_)
        {
            const float m = rm0_ + (rm1_ - rm0_) * u;
            const float x = 0.5f * (l + r);
            float wl = 0.0f, wr = 0.0f;
            for (int k = 0; k < kCombs; ++k)
            {
                Comb& c = comb_[k];
                if (!c.live) continue;
                const int p0 = (w_ - c.di) & kMask;
                const float d = c.buf[p0] + c.df * (c.buf[(p0 - 1) & kMask] - c.buf[p0]);
                c.lp += c.damp * (d - c.lp) + 1.0e-20f;          // + tiny offset: no denormals
                const float y = x * c.ink * c.in + c.g * c.lp;
                c.buf[w_] = y;
                if (c.in < c.inT) c.in = std::min(c.inT, c.in + inStep_);
                else if (c.in > c.inT) c.in = std::max(c.inT, c.in - inStep_);
                if (c.out < c.outT) c.out = std::min(c.outT, c.out + gStep_);
                else if (c.out > c.outT) c.out = std::max(c.outT, c.out - gStep_);
                const float o = y * c.out;
                wl += o * c.pl; wr += o * c.pr;
            }
            w_ = (w_ + 1) & kMask;
            wl = mpc::dsp::fastTanh(wl * 0.6f) * 1.4f;
            wr = mpc::dsp::fastTanh(wr * 0.6f) * 1.4f;
            const float dry = 1.0f - 0.35f * m;
            l = l * dry + wl * m;
            r = r * dry + wr * m;
        }
    }

    // 1.20.1 (Phase 29, CPU; same output bit for bit): n samples of one chunk piece (no tick inside;
    // ph0 = position of L[0] in the chunk) = n calls of process(). The formant filters run filter
    // by filter over the piece and the combs comb by comb (state in registers); every sample still
    // sums the formants j = 0.. and the combs k = 0.. in the same order with the same expressions.
    void processRun(float* L, float* R, int n, int ph0)
    {
        if (fmOn_)
        {
            float yl[kChunk], yr[kChunk];
            for (int i = 0; i < n; ++i) { yl[i] = 0.0f; yr[i] = 0.0f; }
            float lp, bp, hp;
            for (int j = 0; j < nFmt_; ++j)
            {
                mpc::dsp::SVF fl = fl_[j], fr = fr_[j];
                const float g = fg_[j];
                for (int i = 0; i < n; ++i)
                {
                    fl.processAll(L[i], lp, bp, hp); yl[i] += g * bp;
                    fr.processAll(R[i], lp, bp, hp); yr[i] += g * bp;
                }
                fl_[j] = fl; fr_[j] = fr;
            }
            for (int i = 0; i < n; ++i)
            {
                const float u = (float)(ph0 + i + 1) * (1.0f / kChunk);
                const float m = fm0_ + (fm1_ - fm0_) * u;
                L[i] += m * (yl[i] - L[i]);
                R[i] += m * (yr[i] - R[i]);
            }
        }
        if (rmOn_)
        {
            float x[kChunk], wl[kChunk], wr[kChunk];
            for (int i = 0; i < n; ++i) { x[i] = 0.5f * (L[i] + R[i]); wl[i] = 0.0f; wr[i] = 0.0f; }
            for (int k = 0; k < kCombs; ++k)
            {
                Comb& c = comb_[k];
                if (!c.live) continue;
                float* const buf = c.buf;
                const int di = c.di;
                const float df = c.df, damp = c.damp, ink = c.ink, g = c.g, inT = c.inT, outT = c.outT, pl = c.pl, pr = c.pr;
                const float inStep = inStep_, gStep = gStep_;
                float lp = c.lp, in = c.in, out = c.out;
                int w = w_;
                for (int i = 0; i < n; ++i)
                {
                    const int p0 = (w - di) & kMask;
                    const float d = buf[p0] + df * (buf[(p0 - 1) & kMask] - buf[p0]);
                    lp += damp * (d - lp) + 1.0e-20f;          // + tiny offset: no denormals
                    const float y = x[i] * ink * in + g * lp;
                    buf[w] = y;
                    if (in < inT) in = std::min(inT, in + inStep);
                    else if (in > inT) in = std::max(inT, in - inStep);
                    if (out < outT) out = std::min(outT, out + gStep);
                    else if (out > outT) out = std::max(outT, out - gStep);
                    const float o = y * out;
                    wl[i] += o * pl; wr[i] += o * pr;
                    w = (w + 1) & kMask;
                }
                c.lp = lp; c.in = in; c.out = out;
            }
            w_ = (w_ + n) & kMask;
            for (int i = 0; i < n; ++i)
            {
                const float u = (float)(ph0 + i + 1) * (1.0f / kChunk);
                const float m = rm0_ + (rm1_ - rm0_) * u;
                const float a = mpc::dsp::fastTanh(wl[i] * 0.6f) * 1.4f;
                const float b = mpc::dsp::fastTanh(wr[i] * 0.6f) * 1.4f;
                const float dry = 1.0f - 0.35f * m;
                L[i] = L[i] * dry + a * m;
                R[i] = R[i] * dry + b * m;
            }
        }
    }

private:
    struct Comb
    {
        float buf[kBuf];
        float pc = 0.0f, pcT = 0.0f, pending = 0.0f;     // cents above C3 (current / target / after fade)
        bool hasPending = false, live = false;
        int di = 200; float df = 0.0f;                     // delay: integer + fraction (samples)
        float g = 0.0f, ink = 0.0f, damp = 1.0f, lp = 0.0f;
        float in = 0.0f, inT = 0.0f, out = 0.0f, outT = 0.0f;
        float pl = 0.7071f, pr = 0.7071f;
        int idle = 0;                                       // pitch ticks since the input closed
    };

    // Peterson & Barney (1952), adult male averages: F1, F2, F3 (Hz) for A E I O U.
    static constexpr float kVowel[5][kFmt] = {
        {730.0f, 1090.0f, 2440.0f},   // A  /a/ "father"
        {530.0f, 1840.0f, 2480.0f},   // E  /e/ "bed"
        {270.0f, 2290.0f, 3010.0f},   // I  /i/ "heed"
        {570.0f,  840.0f, 2410.0f},   // O  /o/ "bought"
        {300.0f,  870.0f, 2240.0f},   // U  /u/ "who'd"
    };
    static constexpr float kBw[kFmt] = {80.0f, 100.0f, 140.0f};   // bandwidths (Hz)
    static constexpr float kGain[kFmt] = {1.0f, 0.8f, 0.5f};      // relative formant levels
    static constexpr float kMakeup = 4.0f;                          // formant output vs dry level

    float glide(float cur, float t) const
    {
        float v = cur + mixCoef_ * (t - cur);
        if (std::fabs(t - v) < 1.0e-4f) v = t;
        return v;
    }

    void resetFormant()
    {
        for (int j = 0; j < kFmt; ++j) { fl_[j].reset(); fr_[j].reset(); }
    }

    void resetCombs()
    {
        for (int k = 0; k < kCombs; ++k)
        {
            Comb& c = comb_[k];
            std::memset(c.buf, 0, sizeof(c.buf));
            c.lp = 0.0f; c.in = c.inT = c.out = c.outT = 0.0f;
            c.live = false; c.hasPending = false; c.idle = 1 << 20;
            // Fixed pan per comb: spread alternately left / right.
            static const float kPan[kCombs] = {-0.55f, 0.55f, -0.2f, 0.2f, -0.85f, 0.85f};
            const float a = (kPan[k] + 1.0f) * 0.25f * 3.14159265f;
            c.pl = std::cos(a); c.pr = std::sin(a);
        }
        w_ = 0;
    }

    void setFormants()
    {
        setV_ = vpos_; setS_ = shift_;
        nFmt_ = eco ? kEcoFmt : kFmt;
        const int i0 = std::min(3, (int)vpos_);
        const float f = vpos_ - (float)i0;
        const float sh = std::exp2(shift_ / 12.0f);
        for (int j = 0; j < kFmt; ++j)
        {
            const float lf = std::log2(kVowel[i0][j]) + f * (std::log2(kVowel[i0 + 1][j]) - std::log2(kVowel[i0][j]));
            const float hz = std::clamp(std::exp2(lf) * sh, 60.0f, 0.45f * sr_);
            const float q = std::clamp(hz / kBw[j], 2.0f, 10.0f);
            const float res = (2.0f - 1.0f / q) / 1.98f;      // SVF k = 2 - 1.98 res = 1/Q
            fl_[j].set(hz, res); fr_[j].set(hz, res);
            // k * bp = unity peak gain; + 3 dB / oct above 500 Hz so the upper formants stand out
            // against the 1/n spectrum of the oscillators.
            fg_[j] = kGain[j] * kMakeup / q * std::sqrt(std::max(1.0f, hz / 500.0f));
        }
    }

    static float pcDist(float a, float b)   // signed circular distance b - a in cents (-600..600]
    {
        float d = std::fmod(b - a + 1800.0f, 1200.0f);
        if (d < 0.0f) d += 1200.0f;
        return d - 600.0f;
    }

    void tuneComb(Comb& c)
    {
        const float hz = kBaseHz * std::exp2(c.pc / 1200.0f);
        const float P = sr_ / hz;                               // loop period in samples
        const float a = 0.85f * (1.0f - bright);                // loop low-pass pole
        c.damp = 1.0f - a;
        const float w = 6.2831853f * hz / sr_;
        const float tau = std::atan2(a * std::sin(w), 1.0f - a * std::cos(w)) / w;   // LP phase delay
        const float D = std::clamp(P - tau, 2.0f, (float)(kBuf - 3));
        c.di = (int)D; c.df = D - (float)c.di;
        c.g = std::min(0.9985f, std::exp(-6.9078f * P / (std::max(0.05f, decayS) * sr_)));
        c.ink = 0.5f * std::sqrt(1.0f - c.g * c.g);
    }

    // 128-sample grid: follow the sounding pitch classes.
    void retune(const Tick& t)
    {
        const int nc = eco ? kEcoCombs : kCombs;
        bool used[kCombs] = {};
        if (t.n > 0)
        {
            bool placed[kCombs] = {};
            const int n = std::min(t.n, nc);
            // 1) pitch classes already on a comb (within 60 ct): glide there, keep the input open.
            for (int i = 0; i < n; ++i)
            {
                int best = -1; float bd = 60.0f;
                for (int k = 0; k < nc; ++k)
                {
                    const Comb& c = comb_[k];
                    if (used[k] || !c.live || c.inT <= 0.0f) continue;
                    const float ref = c.hasPending ? c.pending : c.pcT;
                    const float d = std::fabs(pcDist(ref, t.pc[i]));
                    if (d < bd) { bd = d; best = k; }
                }
                if (best < 0) continue;
                Comb& c = comb_[best];
                used[best] = placed[i] = true;
                if (c.hasPending) c.pending = c.pending + pcDist(c.pending, t.pc[i]);
                else c.pcT = c.pcT + pcDist(c.pcT, t.pc[i]);
            }
            // 2) new pitch classes: a silent comb snaps; otherwise the comb idle longest fades first.
            for (int i = 0; i < n; ++i)
            {
                if (placed[i]) continue;
                int best = -1, bestIdle = -1;
                for (int k = 0; k < nc; ++k)
                {
                    const Comb& c = comb_[k];
                    if (used[k]) continue;
                    const int idle = (!c.live || c.out == 0.0f) ? (1 << 30) : (c.inT > 0.0f ? -1 : c.idle);
                    if (idle > bestIdle) { bestIdle = idle; best = k; }
                }
                if (best < 0) break;
                Comb& c = comb_[best];
                used[best] = true;
                if (!c.live || c.out == 0.0f) startComb(c, t.pc[i]);
                else { c.pending = t.pc[i]; c.hasPending = true; c.outT = 0.0f; c.inT = 0.0f; }
            }
            // 3) combs without a pitch class: close the input and let them ring out.
            for (int k = 0; k < kCombs; ++k)
                if (!used[k] && comb_[k].live && !comb_[k].hasPending) comb_[k].inT = 0.0f;
        }
        for (int k = 0; k < kCombs; ++k)
        {
            Comb& c = comb_[k];
            if (!c.live) continue;
            if (k >= nc) { c.inT = 0.0f; c.outT = 0.0f; c.hasPending = false; }   // Eco: fade out
            if (c.hasPending && c.out == 0.0f) { startComb(c, c.pending); continue; }
            if (c.inT <= 0.0f && c.idle < (1 << 20)) ++c.idle;
            if (c.out == 0.0f && c.outT == 0.0f) { c.live = false; continue; }
            // Glide toward the target (a pitch bend or a Just / Cosmic retune); out of range = restart.
            c.pc += 0.35f * (c.pcT - c.pc);
            if (std::fabs(c.pcT - c.pc) < 0.01f) c.pc = c.pcT;
            if (c.pc < -150.0f || c.pc > 1350.0f) { c.pending = c.pcT; c.hasPending = true; c.outT = 0.0f; c.inT = 0.0f; }
            tuneComb(c);
        }
    }

    void startComb(Comb& c, float pc)
    {
        std::memset(c.buf, 0, sizeof(c.buf));
        c.lp = 0.0f;
        c.pc = c.pcT = pc - 1200.0f * std::floor(pc / 1200.0f);
        c.hasPending = false; c.live = true;
        c.in = 0.0f; c.inT = 1.0f; c.out = 1.0f; c.outT = 1.0f; c.idle = 0;
        tuneComb(c);
    }

    float sr_ = 44100.0f, mixCoef_ = 0.1f, vCoef_ = 0.05f, gStep_ = 0.001f, inStep_ = 0.001f;
    float fm0_ = 0.0f, fm1_ = 0.0f, rm0_ = 0.0f, rm1_ = 0.0f;
    bool fmOn_ = false, rmOn_ = false;
    float vpos_ = 0.0f, shift_ = 0.0f, setV_ = -1.0f, setS_ = 0.0f;
    int nFmt_ = kFmt;
    mpc::dsp::SVF fl_[kFmt], fr_[kFmt];
    float fg_[kFmt] = {};
    Comb comb_[kCombs];
    int w_ = 0;
};

} // namespace nebula
