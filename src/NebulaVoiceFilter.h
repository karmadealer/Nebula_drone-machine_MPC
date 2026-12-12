// VoiceFilter: the filter of the voices, a support class of the voice synthesis.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
//   shared low-pass   the plain low-pass coefficients of a control tick, computed once for all voices
//                     (shared()), when no voice has a cutoff of its own
//   filter envelope   envTick(): attack with the Bite overshoot, fall to Sustain, release; voiceCut(): a
//                     voice's own cutoff (envelope, velocity, key) and its coefficients
//   multimode filter  tick() once per chunk: the configuration (filter 1 mode, filter 2 mode, route)
//                     crossfades from the previous one over 15 ms, Flt FM glides, filter 2's coefficients
//                     (once for all voices), the comb's delay and feedback. ext() = this chunk needs the
//                     extended filter (anything but the plain low-pass, settled): else the voices run the
//                     plain low-pass loop and nothing here runs.
//                     renderExt(): one voice through the extended filter with its envelope, into the output;
//                     renderExtSb() (NEBULA_SIMD): the same filters of every voice side by side, in place in
//                     the voices' buffers (stereo, comb off).
//
// The voices are the VoiceEngine's (NebulaVoiceEngine.h); the functions are templates on the voice type
// and on the voice container, so this header needs no engine. The filter states live in the voices
// (fl / fr, f2l / f2r, fw / fwr, combLp / combW); the comb lines and the configuration live here.
#pragma once

#include "NebulaTypes.h"
#include "NebulaVoiceLP.h"
#include "NebulaSimd.h"
#include "NebulaFx.h"   // sin01, sameBits
#include "dsp/math.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

class VoiceFilter
{
public:
    static constexpr int kChunk = NebulaGrid::kChunk;
    static constexpr float kWarmK = 1.41421356f;   // LP24 Warm: the fixed-Q (0.707) stage, k = sqrt 2
    static constexpr int kMaxVoices = 8;           // = VoiceEngine::kMaxVoices (renderExtSb's lanes)

    // The comb lines (the only allocation): the longest delay = 1 / 30 Hz (+ the FM swing), a power of
    // two per line, two lines per voice.
    void prepare(float sr, int voices)
    {
        int len = 1;
        while (len < (int)(sr / 30.0f * 1.6f) + 8) len <<= 1;
        combLen_ = len;
        combBuf_.assign((size_t)voices * 2 * (size_t)len, 0.0f);
        combOn_ = false;
    }
    // The caches that depend on the sample rate.
    void invalidate() { lpValid_ = false; flt2CutSet_ = -1.0f; }
    // At the controls' configuration, no crossfade, the comb lines cleared.
    void reset(const VoiceControls& c)
    {
        fltCur_ = fltPrev_ = c.fltT; fltFade0_ = fltFade1_ = 1.0f; fltFm_ = fltFm0_ = c.fltFmT;
    }
    void clearComb() { std::fill(combBuf_.begin(), combBuf_.end(), 0.0f); combOn_ = false; }

    bool ext() const { return fltExt_; }
    bool combOn() const { return combOn_; }
    // The last configuration change has finished its crossfade (the mod routes step the modes only then).
    bool settled() const { return fltFade1_ >= 1.0f; }

    // A new note on voice vi: its comb lines start silent (only while the comb runs).
    void clearComb(int vi)
    {
        if (!combOn_) return;
        std::fill(combBuf_.begin() + (size_t)vi * 2 * (size_t)combLen_, combBuf_.begin() + (size_t)(vi + 1) * 2 * (size_t)combLen_, 0.0f);
    }

    // The shared low-pass of this control tick (tan() only when the cutoff or the resonance moved).
    const VoiceLPCoeffs& shared(const VoiceLP& f, float cutHz, float reso)
    {
        if (!lpValid_ || !nebula::sameBits(cutHz, lpCut_) || !nebula::sameBits(reso, lpRes_))
        { lpValid_ = true; lpCut_ = cutHz; lpRes_ = reso; lpC_ = f.coeffs(cutHz, reso); }
        return lpC_;
    }

    // The filter envelope of one voice, once per control tick (only while Flt Env Amt is not 0). Attack: a linear
    // rise to 1 in Flt Env Atk, the Bite overshoot riding on it (Env Bite x the envelope); at the peak the overshoot
    // falls back with a 40 ms time constant while the envelope falls to Flt Env Sus (time constant Fall / 3); the
    // release falls to 0 with the amp release. Values in 0..2 (1 + Bite at most).
    template <class V>
    static void envTick(V& v, const VoiceControls& vc)
    {
        switch (v.fenvStage)
        {
            case 0:
                v.fenv += vc.fenvAtkStep;
                if (v.fenv >= 1.0f) { v.fenv = 1.0f; v.fenvStage = 1; v.fenvBite = std::max(v.fenvBite, vc.fenvBite); }
                else v.fenvBite = std::max(v.fenvBite * vc.fenvBiteCoef, v.fenv * vc.fenvBite);
                break;
            case 1:
                v.fenv = vc.fenvSus + (v.fenv - vc.fenvSus) * vc.fenvFallCoef;
                v.fenvBite *= vc.fenvBiteCoef;
                break;
            default:
                v.fenv *= v.fenvRelCoef;
                v.fenvBite *= vc.fenvBiteCoef;
                if (v.fenv < 1.0e-6f) v.fenv = 0.0f;
                break;
        }
        if (v.fenvBite < 1.0e-6f) v.fenvBite = 0.0f;
    }

    // This voice's cutoff: the shared log cutoff (knob, filter LFO, routes) + the voice's offset in octaves (Flt Env Amt
    // x the envelope, Vel Bright x velocity: +-2 octaves around velocity 64, Key Track x the note's distance from note 60
    // in octaves), clamped like the shared cutoff. tan() only when the cutoff or the resonance moved (a held note in
    // sustain with a still filter costs nothing).
    template <class V>
    static void voiceCut(V& v, const VoiceControls& vc, float cutLogNow, float reso)
    {
        using mpc::dsp::clamp;
        float ofs = 0.0f;
        if (vc.fenvAmt != 0.0f) ofs += vc.fenvAmt * (v.fenv + v.fenvBite);
        if (vc.velBright != 0.0f) ofs += vc.velBright * 2.0f * clamp(2.0f * (v.vel - 0.55f) / 0.45f - 1.0f, -1.0f, 1.0f);
        if (vc.keyTrack != 0.0f && v.note >= 0) ofs += vc.keyTrack * ((float)(v.note - 60) + 0.01f * v.gl) * (1.0f / 12.0f);
        v.cutOfs = ofs;
        const float cut = clamp(std::exp2(cutLogNow + ofs), 30.0f, 19000.0f);
        if (!nebula::sameBits(cut, v.cutSet) || !nebula::sameBits(reso, v.resSet))
        {
            v.cutSet = cut; v.resSet = reso;
            const VoiceLPCoeffs c = v.fl.coeffs(cut, reso);
            v.fl.set(c); v.fr.set(c);
        }
    }

    // Once per chunk (after the shared cutoff): configuration crossfade, Flt FM glide, filter 2's coefficients
    // and the comb's delay / feedback. reso = the voices' resonance now.
    template <class Voices>
    void tick(Voices& vox, const VoiceControls& vc, float cutHz, float reso, float ctrlCoef, float sr)
    {
        using mpc::dsp::clamp;
        if (fltFade1_ >= 1.0f) fltPrev_ = fltCur_;
        if (vc.fltT != fltCur_)
        {
            // LP24 Warm comes in: its second stage starts from rest (the 15 ms crossfade covers it).
            if (vc.fltT.m1 == 5 && fltCur_.m1 != 5 && fltPrev_.m1 != 5) for (auto& v : vox) { v.fw.reset(); v.fwr.reset(); }
            fltPrev_ = fltCur_; fltCur_ = vc.fltT; fltFade1_ = 0.0f;
        }
        fltFade0_ = fltFade1_;
        if (fltFade1_ < 1.0f) fltFade1_ = std::min(1.0f, fltFade1_ + (float)kChunk / (0.015f * sr));
        fltFm0_ = fltFm_;
        fltFm_ += ctrlCoef * (vc.fltFmT - fltFm_);
        if (std::fabs(vc.fltFmT - fltFm_) < 1.0e-4f) fltFm_ = vc.fltFmT;
        const FltCfg& c = fltCur_; const FltCfg& p = fltPrev_;
        fltExt_ = c.m1 != 0 || c.m2 != 0 || p.m1 != 0 || p.m2 != 0 || fltFm_ != 0.0f || fltFm0_ != 0.0f || fltFade0_ < 1.0f;
        if (!fltExt_) { combOn_ = false; return; }
        if (c.m2 != 0 || p.m2 != 0)
        {
            if (!nebula::sameBits(vc.flt2Oct, flt2OctSet_)) { flt2OctSet_ = vc.flt2Oct; flt2Mul_ = std::exp2(vc.flt2Oct); }
            const float cut2 = clamp(cutHz * flt2Mul_, 20.0f, 20000.0f);
            if (!nebula::sameBits(cut2, flt2CutSet_) || !nebula::sameBits(vc.flt2Reso, flt2ResSet_))
            { flt2CutSet_ = cut2; flt2ResSet_ = vc.flt2Reso; lp2C_ = vox[0].fl.coeffs(cut2, vc.flt2Reso); }
        }
        if (c.m1 == 4 || p.m1 == 4)
        {
            const float d = clamp(sr / clamp(cutHz, 30.0f, 0.25f * sr), 2.0f, (float)combLen_ / 1.6f);
            if (!combOn_)
            {
                std::fill(combBuf_.begin(), combBuf_.end(), 0.0f);
                for (auto& v : vox) { v.combLp[0] = v.combLp[1] = 0.0f; v.combW = 0; }
                combOn_ = true; combD0_ = combD1_ = d;
            }
            else { combD0_ = combD1_; combD1_ = d; }
            combFb_ = 0.35f + 0.6f * reso / 0.9f;            // 0.35 .. 0.95 from Resonance
            combNorm_ = std::sqrt(1.0f - combFb_ * combFb_); // average gain 1
        }
        else combOn_ = false;
    }

    // One voice (index vi) through the extended filter (filter 1 mode, filter 2, route, Flt FM, comb), with
    // the envelope (x velocity x the voice gain), into the output: the place of the plain low-pass loop. The previous
    // and the current configuration are both computed while a change crossfades (same filter states: the SVF
    // gives all its outputs at once). Flt FM: g -> g (1 + m) / (1 - m), m = depth x a sine at osc 1's pitch
    // (twice the sub phase sp), one division per sample for both channels.
    template <class V>
    void renderExt(V& v, int vi, const float* bl, const float* br, const float* sp,
                   float* oL, float* oR, int n, int phase)
    {
        const bool stereo = oR != oL;
        const FltCfg c = fltCur_, p = fltPrev_;
        const bool fade = fltFade0_ < 1.0f;
        const float fa = fltFade0_, fd = (fltFade1_ - fltFade0_) / (float)kChunk;
        const float fm0 = fltFm0_, fmd = (fltFm_ - fltFm0_) / (float)kChunk;
        const bool fm = fltFm_ != 0.0f || fltFm0_ != 0.0f;
        const VoiceLPCoeffs k1 = v.fl.get(), k2 = lp2C_;
        const bool svf1 = c.m1 != 4 || p.m1 != 4, comb = combOn_, f2 = c.m2 != 0 || p.m2 != 0;
        // LP24 Warm: the fixed-Q stage on filter 1's low-pass (coefficients from the same g, k = sqrt 2).
        const bool warm = c.m1 == 5 || p.m1 == 5;
        float w1c = 1.0f, w2c = 0.0f, w3c = 0.0f;
        if (warm) { w1c = 1.0f / (1.0f + k1.g * (k1.g + kWarmK)); w2c = k1.g * w1c; w3c = k1.g * w2c; }
        const int mask = combLen_ - 1;
        float* cb[2] = {nullptr, nullptr};
        if (comb) { cb[0] = &combBuf_[(size_t)vi * 2 * (size_t)combLen_]; cb[1] = cb[0] + combLen_; }
        const float cd0 = combD0_, cdd = (combD1_ - combD0_) / (float)kChunk, cfb = combFb_, cn = combNorm_;
        auto env = v.env;
        const float vel = v.vel;
        int cw = v.combW;
        for (int i = 0; i < n; ++i)
        {
            const float g = env.process() * vel * VoiceControls::kVoiceGain;
            const float t = (float)(phase + 1 + i);
            float a1 = k1.a1, a2 = k1.a2, a3 = k1.a3, b1 = k2.a1, b2 = k2.a2, b3 = k2.a3, dm = 0.0f;
            float e1 = w1c, e2 = w2c, e3 = w3c;
            if (fm)
            {
                dm = 0.75f * (fm0 + fmd * t) * nebula::sin01(2.0f * sp[i]);
                const float u = 1.0f + dm, w = 1.0f - dm, ww = w * w;
                { const float gu = k1.g * u, inv = 1.0f / (ww + gu * (gu + k1.k * w)); a1 = ww * inv; a2 = gu * w * inv; a3 = gu * gu * inv; }
                if (f2) { const float gu = k2.g * u, inv = 1.0f / (ww + gu * (gu + k2.k * w)); b1 = ww * inv; b2 = gu * w * inv; b3 = gu * gu * inv; }
                if (warm) { const float gu = k1.g * u, inv = 1.0f / (ww + gu * (gu + kWarmK * w)); e1 = ww * inv; e2 = gu * w * inv; e3 = gu * gu * inv; }
            }
            const float f = fade ? fa + fd * t : 1.0f;
            for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
            {
                const float x = ch ? br[i] : bl[i];
                float lo = 0.0f, bd = 0.0f, cy = 0.0f, lw = 0.0f;
                if (svf1) (ch ? v.fr : v.fl).step(x, a1, a2, a3, bd, lo);
                if (warm) { float bw; (ch ? v.fwr : v.fw).step(lo, e1, e2, e3, bw, lw); }
                if (comb)
                {
                    float* buf = cb[ch];
                    float d = cd0 + cdd * t;
                    if (fm) d *= 1.0f - 0.5f * dm;
                    const float rp = (float)cw - d + (float)combLen_;
                    const int r0 = (int)rp;
                    const float fr = rp - (float)r0;
                    const float a = buf[r0 & mask], b = buf[(r0 + 1) & mask];
                    float& lp = v.combLp[ch];
                    lp = mpc::dsp::flushDenormal(lp + 0.6f * (a + fr * (b - a) - lp));
                    const float y = x + cfb * lp;
                    buf[cw] = y;
                    cy = y * cn;
                }
                auto sel1 = [&](int m) {
                    switch (m) { case 0: return lo; case 1: return k1.k * bd; case 2: return x - k1.k * bd - lo;
                                 case 3: return x - k1.k * bd; case 5: return lw; default: return cy; } };
                const float y1c = sel1(c.m1);
                float out;
                if (f2)
                {
                    const float in2 = c.route == 0 ? y1c : x;
                    float lo2 = 0.0f, bd2 = 0.0f;
                    (ch ? v.f2r : v.f2l).step(in2, b1, b2, b3, bd2, lo2);
                    auto comb2 = [&](const FltCfg& q, float y1) {
                        if (q.m2 == 0) return y1;
                        const float y2 = q.m2 == 1 ? lo2 : (q.m2 == 2 ? k2.k * bd2 : (q.m2 == 3 ? in2 - k2.k * bd2 - lo2 : in2 - k2.k * bd2));
                        return q.route == 0 ? y2 : 0.70710678f * (y1 + y2); };
                    out = comb2(c, y1c);
                    if (fade) { const float o0 = comb2(p, sel1(p.m1)); out = o0 + f * (out - o0); }
                }
                else
                {
                    out = y1c;
                    if (fade) { const float o0 = sel1(p.m1); out = o0 + f * (out - o0); }
                }
                (ch ? oR : oL)[i] += out * g;
            }
            if (comb) cw = (cw + 1) & mask;
        }
        v.env = env;
        v.combW = cw;
    }

#if NEBULA_SIMD
    // renderExt()'s filters for every voice at once (CPU; the same output bit for bit) when the output is stereo
    // and the comb is off (filter 1 LP / BP / HP / Notch / LP24 Warm, filter 2, route, Flt FM, the configuration
    // crossfade). Lanes = voice channels (2q left, 2q + 1 right), four per vector register (NEON on arm64), two
    // registers interleaved. Each lane runs the scalar code's operations in its order (the Flt FM coefficients are
    // computed per lane: the two channels of a voice get the same values), and the filtered signal goes back into
    // the voice's buffer vb; the caller then adds it with the envelope gain, voice by voice, with the scalar code's
    // expression. fv = the voices (nfv of them), subP = their sub phases.
    template <class Voices>
    void renderExtSb(Voices& vox, const int* fv, int nfv, float (*vb)[2][kChunk], const float (*subP)[kChunk], int n, int phase)
    {
        VoiceLP* f1[2 * kMaxVoices]; VoiceLP* f2[2 * kMaxVoices]; VoiceLP* f3[2 * kMaxVoices]; const VoiceLPCoeffs* k1[2 * kMaxVoices];
        float* xs[2 * kMaxVoices]; const float* sps[2 * kMaxVoices];
        for (int q = 0; q < nfv; ++q)
        {
            auto& v = vox[fv[q]];
            f1[2 * q] = &v.fl; f1[2 * q + 1] = &v.fr;
            f2[2 * q] = &v.f2l; f2[2 * q + 1] = &v.f2r;
            f3[2 * q] = &v.fw; f3[2 * q + 1] = &v.fwr;   // LP24 Warm
            k1[2 * q] = k1[2 * q + 1] = &v.fl.get();   // as renderExt(): filter 1 of both channels uses fl's
            xs[2 * q] = vb[fv[q]][0]; xs[2 * q + 1] = vb[fv[q]][1];
            sps[2 * q] = sps[2 * q + 1] = subP[fv[q]];
        }
        const int m = 2 * nfv;
        int j = 0;
        for (; m - j > 4; j += 8) runG<2>(f1 + j, f2 + j, f3 + j, k1 + j, xs + j, sps + j, m - j < 8 ? m - j : 8, n, phase);
        if (m - j > 0) runG<1>(f1 + j, f2 + j, f3 + j, k1 + j, xs + j, sps + j, m - j, n, phase);
    }
#endif

private:
#if NEBULA_SIMD
    template <int G>
    void runG(VoiceLP* const* f1, VoiceLP* const* f2, VoiceLP* const* f3, const VoiceLPCoeffs* const* k1,
              float* const* xs, const float* const* sps, int m, int n, int phase)
    {
        using nebula::F4; using nebula::f4load; using nebula::f4store; using nebula::f4splat; using nebula::f4transpose;
        constexpr int L = 4 * G;
        const FltCfg c = fltCur_, p = fltPrev_;
        const bool fade = fltFade0_ < 1.0f;
        const float fa = fltFade0_, fd = (fltFade1_ - fltFade0_) / (float)kChunk;
        const float fm0 = fltFm0_, fmd = (fltFm_ - fltFm0_) / (float)kChunk;
        const bool fm = fltFm_ != 0.0f || fltFm0_ != 0.0f;
        const bool f2on = c.m2 != 0 || p.m2 != 0;
        const bool warm = c.m1 == 5 || p.m1 == 5;   // LP24 Warm: the fixed-Q stage after filter 1 (states f3)
        const VoiceLPCoeffs k2 = lp2C_;
        // Unused lanes: a silent filter (a2 = a3 = 0, g = 0) on silent pads; it stays at 0.
        alignas(16) float ka1[L], ka2[L], ka3[L], kg[L], kk[L], s1[L], s2[L], t1[L], t2[L], u1[L], u2[L], wa1[L], wa2[L], wa3[L];
        float padX[kChunk] = {}, padS[kChunk] = {};
        float* x[L]; const float* sp[L];
        for (int j = 0; j < L; ++j)
        {
            const bool on = j < m;
            ka1[j] = on ? k1[j]->a1 : 1.0f; ka2[j] = on ? k1[j]->a2 : 0.0f; ka3[j] = on ? k1[j]->a3 : 0.0f;
            kg[j] = on ? k1[j]->g : 0.0f; kk[j] = on ? k1[j]->k : 2.0f;
            s1[j] = on ? f1[j]->s1() : 0.0f; s2[j] = on ? f1[j]->s2() : 0.0f;
            t1[j] = on ? f2[j]->s1() : 0.0f; t2[j] = on ? f2[j]->s2() : 0.0f;
            x[j] = on ? xs[j] : padX; sp[j] = on ? sps[j] : padS;
            u1[j] = on && warm ? f3[j]->s1() : 0.0f; u2[j] = on && warm ? f3[j]->s2() : 0.0f;
            const float gw = kg[j];
            wa1[j] = 1.0f / (1.0f + gw * (gw + kWarmK)); wa2[j] = gw * wa1[j]; wa3[j] = gw * wa2[j];
        }
        // Lane-major copies of the chunk: X[i][lane] (the input, then the output), S[i][lane] (sub phase).
        alignas(16) float X[kChunk][L], S[kChunk][L];
        {
            int i = 0;
            for (; i + 4 <= n; i += 4)
                for (int g = 0; g < G; ++g)
                {
                    F4 v0 = f4load(x[4 * g] + i), v1 = f4load(x[4 * g + 1] + i), v2 = f4load(x[4 * g + 2] + i), v3 = f4load(x[4 * g + 3] + i);
                    f4transpose(v0, v1, v2, v3);
                    f4store(&X[i][4 * g], v0); f4store(&X[i + 1][4 * g], v1); f4store(&X[i + 2][4 * g], v2); f4store(&X[i + 3][4 * g], v3);
                    if (fm)
                    {
                        F4 w0 = f4load(sp[4 * g] + i), w1 = f4load(sp[4 * g + 1] + i), w2 = f4load(sp[4 * g + 2] + i), w3 = f4load(sp[4 * g + 3] + i);
                        f4transpose(w0, w1, w2, w3);
                        f4store(&S[i][4 * g], w0); f4store(&S[i + 1][4 * g], w1); f4store(&S[i + 2][4 * g], w2); f4store(&S[i + 3][4 * g], w3);
                    }
                }
            for (; i < n; ++i)
                for (int j = 0; j < L; ++j) { X[i][j] = x[j][i]; if (fm) S[i][j] = sp[j][i]; }
        }
        F4 A1[G], A2[G], A3[G], KG[G], KK[G], I1[G], I2[G], J1[G], J2[G], U1[G], U2[G], W1[G], W2[G], W3[G];
        for (int g = 0; g < G; ++g)
        {
            A1[g] = f4load(ka1 + 4 * g); A2[g] = f4load(ka2 + 4 * g); A3[g] = f4load(ka3 + 4 * g);
            KG[g] = f4load(kg + 4 * g); KK[g] = f4load(kk + 4 * g);
            I1[g] = f4load(s1 + 4 * g); I2[g] = f4load(s2 + 4 * g); J1[g] = f4load(t1 + 4 * g); J2[g] = f4load(t2 + 4 * g);
            U1[g] = f4load(u1 + 4 * g); U2[g] = f4load(u2 + 4 * g);
            W1[g] = f4load(wa1 + 4 * g); W2[g] = f4load(wa2 + 4 * g); W3[g] = f4load(wa3 + 4 * g);
        }
        const F4 B1 = f4splat(k2.a1), B2 = f4splat(k2.a2), B3 = f4splat(k2.a3), BG = f4splat(k2.g), BK = f4splat(k2.k);
        for (int i = 0; i < n; ++i)
        {
            const float t = (float)(phase + 1 + i);
            const float dmc = 0.75f * (fm0 + fmd * t);   // renderExt(): dm = (this) * sin01(2 sp)
            const float f = fade ? fa + fd * t : 1.0f;
            for (int g = 0; g < G; ++g)
            {
                const F4 xv = f4load(&X[i][4 * g]);
                F4 a1 = A1[g], a2 = A2[g], a3 = A3[g], b1 = B1, b2 = B2, b3 = B3, e1 = W1[g], e2 = W2[g], e3 = W3[g];
                if (fm)
                {
                    const F4 dm = dmc * nebula::f4sin01(2.0f * f4load(&S[i][4 * g]));
                    const F4 u = 1.0f + dm, w = 1.0f - dm, ww = w * w;
                    { const F4 gu = KG[g] * u, inv = 1.0f / (ww + gu * (gu + KK[g] * w)); a1 = ww * inv; a2 = gu * w * inv; a3 = gu * gu * inv; }
                    if (f2on) { const F4 gu = BG * u, inv = 1.0f / (ww + gu * (gu + BK * w)); b1 = ww * inv; b2 = gu * w * inv; b3 = gu * gu * inv; }
                    if (warm) { const F4 gu = KG[g] * u, inv = 1.0f / (ww + gu * (gu + kWarmK * w)); e1 = ww * inv; e2 = gu * w * inv; e3 = gu * gu * inv; }
                }
                // Filter 1 (VoiceLP::step): band bd, low lo.
                const F4 v3 = xv - I2[g];
                const F4 bd = a1 * I1[g] + a2 * v3;
                const F4 lo = I2[g] + a2 * I1[g] + a3 * v3;
                I1[g] = 2.0f * bd - I1[g];
                I2[g] = 2.0f * lo - I2[g];
                F4 lw = lo;
                if (warm)   // LP24 Warm (VoiceLP::step on filter 1's low-pass)
                {
                    const F4 w3 = lo - U2[g];
                    const F4 bw = e1 * U1[g] + e2 * w3;
                    lw = U2[g] + e2 * U1[g] + e3 * w3;
                    U1[g] = 2.0f * bw - U1[g];
                    U2[g] = 2.0f * lw - U2[g];
                }
                const F4 kv = KK[g];
                auto sel1 = [&](int mm) -> F4 {
                    switch (mm) { case 0: return lo; case 1: return kv * bd; case 2: return xv - kv * bd - lo;
                                  case 5: return lw; default: return xv - kv * bd; } };
                const F4 y1c = sel1(c.m1);
                F4 out;
                if (f2on)
                {
                    const F4 in2 = c.route == 0 ? y1c : xv;
                    const F4 u3 = in2 - J2[g];
                    const F4 bd2 = b1 * J1[g] + b2 * u3;
                    const F4 lo2 = J2[g] + b2 * J1[g] + b3 * u3;
                    J1[g] = 2.0f * bd2 - J1[g];
                    J2[g] = 2.0f * lo2 - J2[g];
                    auto comb2 = [&](const FltCfg& q, F4 y1) -> F4 {
                        if (q.m2 == 0) return y1;
                        F4 y2;
                        if (q.m2 == 1) y2 = lo2;
                        else if (q.m2 == 2) y2 = BK * bd2;
                        else if (q.m2 == 3) y2 = in2 - BK * bd2 - lo2;
                        else y2 = in2 - BK * bd2;
                        if (q.route == 0) return y2;
                        return 0.70710678f * (y1 + y2); };
                    out = comb2(c, y1c);
                    if (fade) { const F4 o0 = comb2(p, sel1(p.m1)); out = o0 + f * (out - o0); }
                }
                else
                {
                    out = y1c;
                    if (fade) { const F4 o0 = sel1(p.m1); out = o0 + f * (out - o0); }
                }
                f4store(&X[i][4 * g], out);
            }
        }
        for (int g = 0; g < G; ++g)
        {
            f4store(s1 + 4 * g, I1[g]); f4store(s2 + 4 * g, I2[g]); f4store(t1 + 4 * g, J1[g]); f4store(t2 + 4 * g, J2[g]);
            f4store(u1 + 4 * g, U1[g]); f4store(u2 + 4 * g, U2[g]);
        }
        for (int j = 0; j < m; ++j) { f1[j]->setState(s1[j], s2[j]); f2[j]->setState(t1[j], t2[j]); }
        if (warm) for (int j = 0; j < m; ++j) f3[j]->setState(u1[j], u2[j]);
        {
            int i = 0;
            for (; i + 4 <= n; i += 4)
                for (int g = 0; g < G; ++g)
                {
                    F4 v0 = f4load(&X[i][4 * g]), v1 = f4load(&X[i + 1][4 * g]), v2 = f4load(&X[i + 2][4 * g]), v3 = f4load(&X[i + 3][4 * g]);
                    f4transpose(v0, v1, v2, v3);
                    f4store(x[4 * g] + i, v0); f4store(x[4 * g + 1] + i, v1); f4store(x[4 * g + 2] + i, v2); f4store(x[4 * g + 3] + i, v3);
                }
            for (; i < n; ++i)
                for (int j = 0; j < m; ++j) x[j][i] = X[i][j];
        }
    }
#endif

    // The configuration: the current one, the previous one (crossfading out), the crossfade over this chunk.
    FltCfg fltCur_, fltPrev_;
    float fltFade0_ = 1.0f, fltFade1_ = 1.0f;
    float fltFm_ = 0.0f, fltFm0_ = 0.0f;   // Flt FM depth (chunk glide; 0 = off)
    // Filter 2: its coefficients (once for all voices) and the inputs they were made for.
    float flt2CutSet_ = -1.0f, flt2ResSet_ = -1.0f, flt2OctSet_ = 99.0f, flt2Mul_ = 2.0f;
    VoiceLPCoeffs lp2C_;
    bool fltExt_ = false, combOn_ = false;
    // The comb: delay at the chunk's start / end (samples), feedback, normalisation; the lines (voices x 2 x combLen_).
    float combD0_ = 100.0f, combD1_ = 100.0f, combFb_ = 0.5f, combNorm_ = 1.0f;
    std::vector<float> combBuf_;
    int combLen_ = 0;
    // The shared low-pass and the cutoff / resonance it was made for.
    bool lpValid_ = false;
    float lpCut_ = 0.0f, lpRes_ = 0.0f;
    VoiceLPCoeffs lpC_;
};
