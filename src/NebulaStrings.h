// Nebula - 1.18 Strings stage: a bank of sympathetic strings tuned to the key / scale (Phase 25).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Sits on the synth bus after Low Cut / Air / Colour / Grain and before the tape. Nebula skips it
// entirely while Strings Mix is 0 (the default) and its dry / wet ramp has ended, so projects and
// programs without it stay bit-exact.
//
// Signal flow (own design; textbook Karplus-Strong / digital waveguide string, no third-party code):
//   bus L/R -> mono sum -> every string (in parallel):
//     y = g x LossLP( Dispersion( Tuning( delay(y, D) ) ) ) + in x ink
//       delay     integer delay line (preallocated, one per string)
//       Tuning    first-order allpass (Thiran), fractional part of the loop period
//       Dispersion first-order allpass, fixed coefficient: phase delay falls with frequency, so the
//                 upper partials run slightly sharp (a stiff string, not a perfect comb)
//       LossLP    one-pole low-pass, cutoff = (10 .. 80) x the string's pitch (Strings Bright):
//                 the upper partials die first, the fundamental rings longest
//       g         loop gain from Strings Decay (T60 at the string's pitch, the low-pass loss at
//                 that pitch compensated), hard-limited to 0.9995 (loop gain < 1 at every
//                 frequency: allpasses are lossless, the low-pass never exceeds 1)
//       ink       0.18 x sqrt(1 - g^2): input power-normalised, so a longer decay does not get louder
//                 on noise, it only rings longer (and blooms on a sustained partial)
//   -> equal-power pan per string (low strings left, high right, neighbours interleaved; Strings
//      Spread scales the width) -> soft clip -> out = dry x (1 - 0.3 m) + wet x m (m = Strings Mix,
//      gains ramp over 128 samples).
// Tuning: the strings sit on the notes of the Harmony Root / Scale (Free = root, 2nd, 4th, 5th),
//   from the root in octave 3 (C3-B3) upwards over Strings Range (1-3 octaves) plus the root on top.
//   If the scale gives more notes than strings (Eco 6, Normal 12, High 16), the most consonant
//   ones win (root, fifth, fourth, ...; lower octaves first). Just / Cosmic tuning as the drone
//   (Harmony::justDev around the tonic). Strings Detune moves each string by a fixed amount of
//   up to +-12 ct (deterministic table): slow beating against the drone.
//   The loop period accounts for the phase delays of the three loop filters at the string's
//   pitch (Newton step on the Thiran coefficient), so a string rings within ~0.1 ct of its note.
// Retuning: a small move (< 30 ct: Just / Cosmic retune) glides on the 128 grid; a new note
//   fades the string out (60 ms), clears it and starts it at the new note with its input fading
//   in (150 ms). No pitch sweeps through old content.
// Real time: delay lines allocated in prepare(); no allocation / locks in process(); the per-sample
//   loop has no transcendental functions (exp / atan2 only when a string is retuned or Decay /
//   Bright move). Control: settings latched on the absolute 128-sample grid (tick), so the output
//   does not depend on the host's block size.
#pragma once

#include "dsp/math.h"
#include "NebulaHarmony.h"
#include "NebulaSimd.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nebula {

struct SympStrings
{
    static constexpr int kMax = 16;
    static constexpr int kEco = 6, kNormal = 12, kHigh = 16;
    static constexpr int kTick = 128;
    static constexpr int kBaseNote = 48;            // C3: the bank starts at the root in octave 3
    static constexpr float kDisp = -0.4f;           // dispersion allpass coefficient (stiffness)
    static constexpr float kDetuneCt = 12.0f;       // Strings Detune 100 % = up to +-12 ct
    static constexpr float kGMax = 0.9995f;

    // ---- targets (set per block by Nebula::readParams, latched at the next tick) ----------
    float mixT = 0.0f;          // 0..1
    float muteG = 1.0f;         // 1.60 Mute Strings: the layer's gain (fades 1 <-> 0)
    float decayT = 8.0f;        // T60 at the string's pitch, s (1..30)
    float brightT = 0.5f;       // 0..1
    float spreadT = 0.7f;       // 0..1
    float detuneT = 0.15f;      // 0..1
    float shiftT = 0.0f;        // 1.53: Black Hole redshift in cents (glides like a Just retune)
    int rangeT = 1;             // 0..2 = 1..3 octaves
    int countT = kNormal;       // strings available (Quality)
    int rootT = 0;              // Harmony Root (pitch class)
    uint16_t maskT = 0;         // Harmony::scaleMask (0 = Free)
    int tuningT = 0;            // 0 Equal, 1 Just, 2 Cosmic
    int centerPcT = 0;          // tonic of Just / Cosmic (Harmony::planet for Cosmic)
    float centerCentsT = 0.0f;  // its offset from equal temperament
    int solo = -1;              // test hook (stringtest): >= 0 = only that string takes input

    // ---- 1.19 (Phase 26) modulation from Nebula's mod matrix / Express ----------------------
    // One entry per 128-sample tick (ring indexed by the absolute tick number, written by Nebula
    // on its control grid), read when the tick latches: block-size independent. Null ring or
    // all offsets 0 = the 1.18 arithmetic exactly. Mix / Bright + 0.6 x mod, Decay x 2^(2 x mod).
    // 1.56: + prog = the Parallel chord progression's shift in cents (Nebula's progLay_ at this tick).
    struct Mod { float mix = 0.0f, decay = 0.0f, bright = 0.0f, prog = 0.0f; };
    const Mod* modRing = nullptr;
    uint32_t modMask = 0;
    bool modOn = false;         // a route targets Str Mix: run the stage even at Str Mix 0

    void prepare(float sr)
    {
        sr_ = sr;
        int n = 1;
        // The lowest string is C3 (131 Hz); the Black Hole redshift (-12 st) and a progression can take it down to ~49 Hz.
        // Up to 1.81 the line ended at ~86 Hz: a string asked for less rang up to 6 semitones too high.
        while ((float)n < sr / 48.0f + 8.0f) n <<= 1;
        if (n != len_)
        {
            len_ = n; mask_ = n - 1;
            buf_.assign((size_t)kMax * (size_t)n, 0.0f);
        }
        inStep_ = 1.0f / (0.15f * sr);
        outStep_ = 1.0f / (0.06f * sr);
        setKey_ = -1; coefDecay_ = coefBright_ = -1.0f; panSpread_ = -1.0f;
    }

    void reset()
    {
        active_ = false;
        dG_ = 1.0f; wG_ = 0.0f; left_ = 0;
        mix_ = mixSet_ = 0.0f; dT_ = 1.0f; wT_ = 0.0f;
        for (int k = 0; k < kMax; ++k) S_[k] = Str();
        nAct_ = 0; w_ = 0;
        setKey_ = -1; panSpread_ = -1.0f;
    }

    // Hard reset: settings as they are now, no ramp (a project opens with its Strings Mix).
    void snap(uint64_t clock = 0)
    {
        latch(clock);
        dG_ = dT_; wG_ = wT_; left_ = 0;
        if (mix_ > 0.0f) start();
    }

    bool needsRun() const { return active_ || mixT > 0.0f || modOn; }
    bool active() const { return active_; }
    int strings() const { return nNotes_; }
    // Pitch of string k in cents above MIDI note 0 (A4 = 6900), for the harness.
    float stringCents(int k) const { return S_[k].cur; }
    float stringHz(int k) const { return 440.0f * std::exp2((S_[k].cur - 6900.0f) / 1200.0f); }

    // L/R in place; clock = absolute sample index of L[0].
    void process(float* L, float* R, int n, uint64_t clock)
    {
        int o = 0;
        while (o < n)
        {
            const uint64_t c = clock + (uint64_t)o;
            if ((c % kTick) == 0) tick(c);
            const int m = std::min(n - o, kTick - (int)(c % kTick));
            if (active_) segment(L + o, R + o, m);
            o += m;
        }
    }

private:
    struct Str
    {
        bool live = false, hasPending = false;
        float cur = 0.0f, tgt = 0.0f, pending = 0.0f;   // pitch in cents above MIDI 0
        int di = 100;                                    // integer delay (samples)
        float at = 0.0f;                                 // Thiran coefficient
        float tx = 0.0f, ty = 0.0f, dx = 0.0f, dy = 0.0f, lp = 0.0f;   // filter states
        float lpb = 1.0f;                                // 1 - pole of the loss low-pass
        float g = 0.0f, ink = 0.0f;
        float in = 0.0f, inT = 0.0f, out = 0.0f, outT = 0.0f;
        float gl = 0.7071f, gr = 0.7071f;
        bool dirty = true;                               // coefficients to recompute
    };

    void latch(uint64_t c)
    {
        float mx = mixT, dc = decayT, br = brightT, sh = shiftT;
        if (modRing != nullptr)
        {
            const Mod& md = modRing[(uint32_t)(c / kTick) & modMask];
            if (md.prog != 0.0f) sh += md.prog;   // 1.56 (0: the 1.55 arithmetic)
            if (md.mix != 0.0f) mx += 0.6f * md.mix;
            if (md.decay != 0.0f) dc *= std::exp2(std::min(2.0f, std::max(-2.0f, 2.0f * md.decay)));
            if (md.bright != 0.0f) br += 0.6f * md.bright;
        }
        mix_ = std::min(1.0f, std::max(0.0f, mx)) * muteG;   // 1.60 Mute Strings (x 1: the same bits)
        decay_ = std::min(30.0f, std::max(1.0f, dc));
        bright_ = std::min(1.0f, std::max(0.0f, br));
        spread_ = std::min(1.0f, std::max(0.0f, spreadT));
        detune_ = std::min(1.0f, std::max(0.0f, detuneT));
        range_ = std::min(2, std::max(0, rangeT));
        count_ = std::min(kMax, std::max(1, countT));
        root_ = ((rootT % 12) + 12) % 12;
        mask_s_ = maskT;
        tuning_ = std::min(2, std::max(0, tuningT));
        centerPc_ = ((centerPcT % 12) + 12) % 12;
        centerCents_ = centerCentsT;
        shift_ = sh;
        if (mix_ != mixSet_)
        {
            mixSet_ = mix_;
            dT_ = 1.0f - 0.3f * mix_;
            wT_ = mix_ * kMakeup;
        }
    }

    void tick(uint64_t c)
    {
        latch(c);
        if (dT_ != dG_ || wT_ != wG_)
        {
            dStep_ = (dT_ - dG_) * (1.0f / kTick);
            wStep_ = (wT_ - wG_) * (1.0f / kTick);
            left_ = kTick;
        }
        if (!active_ && mix_ > 0.0f) start();
        else if (active_ && mix_ == 0.0f && wG_ == 0.0f && left_ == 0) { active_ = false; return; }
        if (active_) control();
    }

    // Stage switched on: every string from silence.
    void start()
    {
        active_ = true;
        std::fill(buf_.begin(), buf_.end(), 0.0f);
        for (int k = 0; k < kMax; ++k) S_[k] = Str();
        w_ = 0; setKey_ = -1; panSpread_ = -1.0f;
        control();
    }

    // Notes of the bank for the current key (only when the key changes).
    void layout()
    {
        const int key = root_ | (range_ << 4) | (count_ << 6) | ((int)mask_s_ << 11);
        if (key == setKey_) return;
        setKey_ = key;
        uint16_t m = mask_s_;
        if (m == 0) m = (1 << 0) | (1 << 2) | (1 << 5) | (1 << 7);   // Free: root, 2nd, 4th, 5th
        int cand[3 * 12 + 1], rank[3 * 12 + 1], nc = 0;
        const int oct = range_ + 1;
        for (int o = 0; o < oct; ++o)
            for (int s = 0; s < 12; ++s)
                if ((m >> s) & 1) { cand[nc] = kBaseNote + root_ + 12 * o + s; rank[nc] = Harmony::dissonance(s) * 4 + o; ++nc; }
        cand[nc] = kBaseNote + root_ + 12 * oct; rank[nc] = oct; ++nc;   // root on top
        // Most consonant first (stable), keep count_, then sort by pitch.
        int idx[3 * 12 + 1];
        for (int i = 0; i < nc; ++i) idx[i] = i;
        for (int i = 1; i < nc; ++i)
            for (int j = i; j > 0 && rank[idx[j - 1]] > rank[idx[j]]; --j) std::swap(idx[j - 1], idx[j]);
        nNotes_ = std::min(nc, count_);
        for (int i = 0; i < nNotes_; ++i) notes_[i] = cand[idx[i]];
        std::sort(notes_, notes_ + nNotes_);
    }

    float targetCents(int k) const
    {
        static const float kDet[kMax] = {0.62f, -0.48f, 0.15f, -0.91f, 0.83f, -0.27f, 0.44f, -0.66f,
                                         0.97f, -0.12f, -0.79f, 0.33f, -0.55f, 0.71f, -0.38f, 0.24f};
        const int note = notes_[k];
        const float just = tuning_ != 0 ? centerCents_ + Harmony::justDev(note - centerPc_) : 0.0f;
        const float t = 100.0f * (float)note + just + detune_ * kDetuneCt * kDet[k];
        return shift_ != 0.0f ? t + shift_ : t;   // 1.53 (0: the 1.52 arithmetic)
    }

    // 128-sample grid: follow the key, glide / restart strings, refresh coefficients.
    void control()
    {
        layout();
        const bool coefMoved = decay_ != coefDecay_ || bright_ != coefBright_;
        coefDecay_ = decay_; coefBright_ = bright_;
        nAct_ = 0;
        for (int k = 0; k < kMax; ++k)
        {
            Str& s = S_[k];
            if (k < nNotes_)
            {
                const float t = targetCents(k);
                if (!s.live) begin(k, t);
                else
                {
                    const float ref = s.hasPending ? s.pending : s.tgt;
                    if (std::fabs(t - ref) > 30.0f || s.hasPending)
                    {
                        s.pending = t;
                        if (!s.hasPending) { s.hasPending = true; s.outT = 0.0f; s.inT = 0.0f; }
                    }
                    else s.tgt = t;
                }
            }
            else if (s.live) { s.hasPending = false; s.inT = 0.0f; s.outT = 0.0f; }
            if (!s.live) continue;
            if (s.out == 0.0f && s.outT == 0.0f)
            {
                if (s.hasPending) begin(k, s.pending);
                else { s.live = false; continue; }
            }
            if (s.cur != s.tgt)
            {
                s.cur += 0.35f * (s.tgt - s.cur);
                if (std::fabs(s.tgt - s.cur) < 0.01f) s.cur = s.tgt;
                s.dirty = true;
            }
            if (s.dirty || coefMoved) tune(s);
            if (solo >= 0 && k != solo) s.in = s.inT = 0.0f;
            act_[nAct_++] = k;
        }
        if (spread_ != panSpread_ || nNotes_ != panN_)
        {
            panSpread_ = spread_; panN_ = nNotes_;
            for (int k = 0; k < kMax; ++k)
            {
                // Low strings left, high right; neighbours on opposite sides.
                const float lin = nNotes_ > 1 ? 2.0f * (float)k / (float)(nNotes_ - 1) - 1.0f : 0.0f;
                const float pos = std::min(1.0f, std::max(-1.0f, spread_ * (0.6f * lin + 0.4f * ((k & 1) ? 1.0f : -1.0f))));
                const float a = (pos + 1.0f) * 0.78539816f;
                S_[k].gl = std::cos(a); S_[k].gr = std::sin(a);
            }
        }
    }

    void begin(int k, float cents)
    {
        Str& s = S_[k];
        std::fill(buf_.begin() + (size_t)k * (size_t)len_, buf_.begin() + (size_t)(k + 1) * (size_t)len_, 0.0f);
        s.tx = s.ty = s.dx = s.dy = s.lp = 0.0f;
        s.cur = s.tgt = cents; s.hasPending = false; s.live = true;
        s.in = 0.0f; s.inT = 1.0f; s.out = 1.0f; s.outT = 1.0f;
        s.dirty = true;
    }

    // Phase delay (samples) at w of the first-order allpass (c + z^-1) / (1 + c z^-1).
    static float apDelay(float c, float w) { return 1.0f - 2.0f * std::atan2(c * std::sin(w), 1.0f + c * std::cos(w)) / w; }

    void tune(Str& s)
    {
        s.dirty = false;
        const float hz = 440.0f * std::exp2((s.cur - 6900.0f) / 1200.0f);
        const float P = sr_ / hz;
        const float w = 6.2831853f * hz / sr_;
        // Loss low-pass: cutoff (10 .. 80) x pitch, at most 0.45 sr.
        const float fc = std::min(0.45f * sr_, hz * (10.0f + 70.0f * bright_));
        const float a = std::exp(-6.2831853f * fc / sr_);
        s.lpb = 1.0f - a;
        const float mag = (1.0f - a) / std::sqrt(1.0f - 2.0f * a * std::cos(w) + a * a);
        const float tLp = std::atan2(a * std::sin(w), 1.0f - a * std::cos(w)) / w;
        const float rest = std::min((float)(len_ - 4), std::max(2.5f, P - tLp - apDelay(kDisp, w)));
        s.di = (int)(rest - 0.5f);
        float d = rest - (float)s.di;                    // [0.5, 1.5)
        for (int it = 0; it < 2; ++it)
        {
            const float c = (1.0f - d) / (1.0f + d);
            d -= apDelay(c, w) - (rest - (float)s.di);
        }
        s.at = (1.0f - d) / (1.0f + d);
        const float gT = std::exp(-6.9077553f * P / (decay_ * sr_));
        s.g = std::min(kGMax, gT / mag);
        s.ink = kIn * std::sqrt(std::max(0.0f, 1.0f - gT * gT));
    }

    // 1.7 (FX Phase 27, CPU; same output bit for bit as 1.18): string by string over the segment
    // (state in registers, the in / out ramp tests hoisted while both are settled), each sample's
    // wet sum still accumulated over the strings in the same order (wl[i] = 0 + s0 + s1 + ...).
    template <bool Ramp>
    void runString(Str& s, float* b, const float* xs, float* wl, float* wr, int m) const
    {
        const float at = s.at, lpb = s.lpb, g = s.g, ink = s.ink, gl = s.gl, gr = s.gr;
        float tx = s.tx, ty = s.ty, dx = s.dx, dy = s.dy, lp = s.lp, in = s.in, out = s.out;
        const float inT = s.inT, outT = s.outT;
        const int di = s.di, msk = mask_;
        int w = w_;
        for (int i = 0; i < m; ++i)
        {
            const float v = b[(w - di) & msk];
            const float t = at * (v - ty) + tx; tx = v; ty = t;                    // tuning allpass
            const float d = kDisp * (t - dy) + dx; dx = t; dy = d;                 // dispersion
            lp += lpb * (d - lp) + 1.0e-20f;                                       // loss low-pass
            const float y = g * lp + xs[i] * ink * in;
            b[w] = y;
            if (Ramp)
            {
                if (in != inT) in = in < inT ? std::min(inT, in + inStep_) : std::max(inT, in - inStep_);
                if (out != outT) out = out < outT ? std::min(outT, out + outStep_) : std::max(outT, out - outStep_);
            }
            const float o = y * out;
            wl[i] += o * gl; wr[i] += o * gr;
            w = (w + 1) & msk;
        }
        s.tx = tx; s.ty = ty; s.dx = dx; s.dy = dy; s.lp = lp; s.in = in; s.out = out;
    }

    // 1.20.1 (Nebula Phase 29 / FX 1.7.1, CPU; same output bit for bit): two strings side by side
    // (independent recurrences overlap on an in-order core); each sample still adds string a,
    // then string b, to the wet sums, so the sums keep the order of runString() one after another.
    template <bool RampA, bool RampB>
    void runPair(Str& sa, float* ba, Str& sb, float* bb, const float* xs, float* wl, float* wr, int m) const
    {
        const float atA = sa.at, lpbA = sa.lpb, gA = sa.g, inkA = sa.ink, glA = sa.gl, grA = sa.gr;
        float txA = sa.tx, tyA = sa.ty, dxA = sa.dx, dyA = sa.dy, lpA = sa.lp, inA = sa.in, outA = sa.out;
        const float inTA = sa.inT, outTA = sa.outT;
        const float atB = sb.at, lpbB = sb.lpb, gB = sb.g, inkB = sb.ink, glB = sb.gl, grB = sb.gr;
        float txB = sb.tx, tyB = sb.ty, dxB = sb.dx, dyB = sb.dy, lpB = sb.lp, inB = sb.in, outB = sb.out;
        const float inTB = sb.inT, outTB = sb.outT;
        const int diA = sa.di, diB = sb.di, msk = mask_;
        int w = w_;
        for (int i = 0; i < m; ++i)
        {
            const float vA = ba[(w - diA) & msk];
            const float vB = bb[(w - diB) & msk];
            const float tA = atA * (vA - tyA) + txA; txA = vA; tyA = tA;
            const float tB = atB * (vB - tyB) + txB; txB = vB; tyB = tB;
            const float dA = kDisp * (tA - dyA) + dxA; dxA = tA; dyA = dA;
            const float dB = kDisp * (tB - dyB) + dxB; dxB = tB; dyB = dB;
            lpA += lpbA * (dA - lpA) + 1.0e-20f;
            lpB += lpbB * (dB - lpB) + 1.0e-20f;
            const float yA = gA * lpA + xs[i] * inkA * inA;
            const float yB = gB * lpB + xs[i] * inkB * inB;
            ba[w] = yA;
            bb[w] = yB;
            if (RampA)
            {
                if (inA != inTA) inA = inA < inTA ? std::min(inTA, inA + inStep_) : std::max(inTA, inA - inStep_);
                if (outA != outTA) outA = outA < outTA ? std::min(outTA, outA + outStep_) : std::max(outTA, outA - outStep_);
            }
            if (RampB)
            {
                if (inB != inTB) inB = inB < inTB ? std::min(inTB, inB + inStep_) : std::max(inTB, inB - inStep_);
                if (outB != outTB) outB = outB < outTB ? std::min(outTB, outB + outStep_) : std::max(outTB, outB - outStep_);
            }
            const float oA = yA * outA;
            const float oB = yB * outB;
            wl[i] += oA * glA; wr[i] += oA * grA;
            wl[i] += oB * glB; wr[i] += oB * grB;
            w = (w + 1) & msk;
        }
        sa.tx = txA; sa.ty = tyA; sa.dx = dxA; sa.dy = dyA; sa.lp = lpA; sa.in = inA; sa.out = outA;
        sb.tx = txB; sb.ty = tyB; sb.dx = dxB; sb.dy = dyB; sb.lp = lpB; sb.in = inB; sb.out = outB;
    }

    void segment(float* L, float* R, int m)
    {
        float* const base = buf_.data();
        float xs[kTick], sl[kTick], sr[kTick];
        NEBULA_VEC for (int i = 0; i < m; ++i) { xs[i] = 0.5f * (L[i] + R[i]); sl[i] = 0.0f; sr[i] = 0.0f; }
        int j = 0;
        for (; j + 2 <= nAct_; j += 2)
        {
            Str& sa = S_[act_[j]]; Str& sb = S_[act_[j + 1]];
            float* ba = base + (size_t)act_[j] * (size_t)len_;
            float* bb = base + (size_t)act_[j + 1] * (size_t)len_;
            const bool ra = !(sa.in == sa.inT && sa.out == sa.outT), rb = !(sb.in == sb.inT && sb.out == sb.outT);
            if (!ra && !rb) runPair<false, false>(sa, ba, sb, bb, xs, sl, sr, m);
            else if (!ra) runPair<false, true>(sa, ba, sb, bb, xs, sl, sr, m);
            else if (!rb) runPair<true, false>(sa, ba, sb, bb, xs, sl, sr, m);
            else runPair<true, true>(sa, ba, sb, bb, xs, sl, sr, m);
        }
        for (; j < nAct_; ++j)
        {
            Str& s = S_[act_[j]];
            float* b = base + (size_t)act_[j] * (size_t)len_;
            if (s.in == s.inT && s.out == s.outT) runString<false>(s, b, xs, sl, sr, m);
            else runString<true>(s, b, xs, sl, sr, m);
        }
        w_ = (w_ + m) & mask_;
        for (int i = 0; i < m; ++i)
        {
            float wl = sl[i], wr = sr[i];
            wl = mpc::dsp::fastTanh(wl * 0.5f) * 2.0f;
            wr = mpc::dsp::fastTanh(wr * 0.5f) * 2.0f;
            if (left_ > 0)
            {
                dG_ += dStep_; wG_ += wStep_;
                if (--left_ == 0) { dG_ = dT_; wG_ = wT_; }
            }
            L[i] = L[i] * dG_ + wl * wG_;
            R[i] = R[i] * dG_ + wr * wG_;
        }
    }

    // Input level: a drone's partials that meet strings ring up ~15 dB over the bus (measured on a
    // detuned saw chord, nearly independent of Decay / Bright thanks to the power normalisation),
    // so the input is scaled -15 dB: wet ~ dry, and the soft clip only touches peaks.
    static constexpr float kIn = 0.18f;
    static constexpr float kMakeup = 1.0f;

    float sr_ = 44100.0f, inStep_ = 0.001f, outStep_ = 0.001f;
    std::vector<float> buf_;
    int len_ = 0, mask_ = 0, w_ = 0;
    Str S_[kMax];
    int act_[kMax] = {}, nAct_ = 0;
    int notes_[kMax] = {}, nNotes_ = 0, setKey_ = -1, panN_ = -1;
    bool active_ = false;
    float mix_ = 0.0f, mixSet_ = 0.0f, decay_ = 8.0f, bright_ = 0.5f, spread_ = 0.7f, detune_ = 0.15f;
    int range_ = 1, count_ = kNormal, root_ = 0, tuning_ = 0, centerPc_ = 0;
    uint16_t mask_s_ = 0;
    float centerCents_ = 0.0f;
    float shift_ = 0.0f;   // 1.53
    float coefDecay_ = -1.0f, coefBright_ = -1.0f, panSpread_ = -1.0f;
    float dG_ = 1.0f, wG_ = 0.0f, dT_ = 1.0f, wT_ = 0.0f, dStep_ = 0.0f, wStep_ = 0.0f;
    int left_ = 0;
};

} // namespace nebula
