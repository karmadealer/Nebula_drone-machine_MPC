// Nebula - 1.16 Spectral Freeze (Phase 23; Nebula 1.16.0, Nebula FX 1.5.0).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Freeze Mode Spectral: when Freeze engages, the magnitude spectrum of the reverb's wet output is
// captured and then resynthesised endlessly with randomised, drifting phases (STFT overlap-add).
// The result has the colour of the frozen tail but no loop: no slow beat, no fade, no repeating
// pattern. Own code: textbook radix-2 FFT and STFT overlap-add; the random-phase resynthesis idea
// is a textbook technique; no code taken from anywhere.
// Nothing here runs while Freeze Mode is Classic or Freeze is off.
//
// Signal flow (per channel, stereo packed into one complex FFT: x = L + i R):
//   capture: reverb wet L/R, 2N samples -> 3 frames (Hann window, hop N/2) -> forward FFT ->
//            power |L(k)|^2, |R(k)|^2 averaged over the 3 frames -> magnitudes (level matched:
//            Parseval, so the resynthesis has the RMS of the captured window)
//   resynth: every hop (N/2): bins = magnitude x unit phasor -> one inverse FFT (via conj +
//            forward FFT) -> sine window -> overlap-add (sine^2 at 50 % overlap sums to exactly 1).
//            Phases: random at the start, then per bin and channel phase += pi k (the bin's own
//            rotation over a hop) + a random +-90 degrees + a random +-11 degrees, every frame.
//            Overlapping frames of one bin are then always near quadrature, so their cross term
//            has zero mean (no ripple at the hop rate) and little variance, while the random
//            +-90 degree steps decorrelate neighbouring bins within a hop or two (no periodic beat
//            between them) and let every phase drift slowly and endlessly (no loop). Measured
//            (spectest): short-term level (3 s) within +-0.4 dB over 60 s; 1 s windows wander a
//            few tenths of a dB, like any stationary noise with the same spectrum (fully random
//            phases per frame: up to +-1 dB). Smaller steps (+-45 / +-22 degrees) were tried: they
//            leave a line at the hop rate (frames add coherently); +-180 degrees is worse still.
//   output:  wet = live x cos(pL pi/2) + spectral x gS. Freeze on: once the first resynthesised
//            frame plays, pL and gS glide 0 -> 1 in 0.6 s (equal power). Freeze off: the live
//            reverb glides back in 0.6 s and the spectral layer decays like a reverb tail
//            (-60 dB in the reverb's decay time from Rev Size). Freeze on again while that tail
//            still sounds: a new capture (the old tail keeps decaying meanwhile), then the new
//            spectrum fades in from the tail's current level (overlap-add crossfades frames).
// FFT size N: 8192 at 44.1 / 48 kHz (186 / 171 ms), 16384 above 50 kHz; Quality Eco: half.
// Real time: every buffer is allocated in prepare(); the FFT work of a hop is cut into small
//   units (128 butterflies / 128 bins / 256 samples) spread evenly over the hop's samples, so
//   every block does the same amount of work whatever its size (no spikes). The live reverb keeps
//   running underneath (it is what Freeze off releases into).
// Determinism: Freeze is latched on the absolute 128-sample grid, then everything runs on a
//   sample clock with a fixed random sequence: the output does not depend on the block size.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nebula {

struct SpectralFreeze
{
    static constexpr int kFrames = 3;        // analysis frames averaged (hop N/2 -> 2N samples)
    static constexpr int kPhases = 1024;     // random phase table
    static constexpr int kBfUnit = 128;      // butterflies per FFT unit
    static constexpr int kBinUnit = 128;     // bins per fill / accumulate / finalize unit
    static constexpr int kSmpUnit = 256;     // samples per window-fill / overlap-add / clear unit

    void prepare(float sr)
    {
        sr_ = sr;
        nMax_ = sr > 50000.0f ? 16384 : 8192;
        logMax_ = 0; while ((1 << logMax_) < nMax_) ++logMax_;
        re_.assign((size_t)nMax_, 0.0f); im_.assign((size_t)nMax_, 0.0f);
        win_.assign((size_t)nMax_, 0.0f);
        for (int n = 0; n < nMax_; ++n) win_[(size_t)n] = (float)std::sin(3.14159265358979323846 * n / nMax_);
        // Twiddles exp(-i pi j / h) for every stage half-size h = 4 .. nMax/2, stored at h - 4.
        twr_.assign((size_t)nMax_, 0.0f); twi_.assign((size_t)nMax_, 0.0f);
        for (int h = 4; h <= nMax_ / 2; h <<= 1)
            for (int j = 0; j < h; ++j)
            {
                const double a = -3.14159265358979323846 * j / h;
                twr_[(size_t)(h - 4 + j)] = (float)std::cos(a); twi_[(size_t)(h - 4 + j)] = (float)std::sin(a);
            }
        rev_.assign((size_t)nMax_, 0u);
        for (int k = 0; k < nMax_; ++k)
        {
            uint32_t r = 0;
            for (int b = 0; b < logMax_; ++b) if (k & (1 << b)) r |= 1u << (logMax_ - 1 - b);
            rev_[(size_t)k] = r;
        }
        for (int c = 0; c < 2; ++c)
        {
            ring_[c].assign((size_t)(2 * nMax_), 0.0f);
            ph_[c].assign((size_t)(nMax_ / 2), 0);
            cap_[c].assign((size_t)(2 * nMax_), 0.0f);
            acc_[c].assign((size_t)(nMax_ / 2 + 1), 0.0f);
            magA_[c].assign((size_t)(nMax_ / 2 + 1), 0.0f);
            magB_[c].assign((size_t)(nMax_ / 2 + 1), 0.0f);
        }
        for (int i = 0; i < kPhases; ++i)
        {
            const double a = 6.283185307179586 * i / kPhases;
            pc_[i] = (float)std::cos(a); ps_[i] = (float)std::sin(a);
        }
        fadeStep_ = 1.0f / (0.6f * sr_);
        rtSet_ = -1.0f;
        reset();
    }

    void reset()
    {
        run_ = capturing_ = hold_ = pendingFadeIn_ = false;
        pL_ = pS_ = gS_ = 0.0f;
        s_ = 0; hopPos_ = 0; credit_ = 0; units_ = 0;
        nTasks_ = 0; task_ = 0; unit_ = 0;
        rng_ = 0x9E3779B9u;
        mag_ = 0;
        freshPh_ = true;
    }

    bool needsRun() const { return run_ || capturing_; }
    bool active() const { return needsRun(); }

    // Called on the absolute 128-sample grid. engaged = Freeze on with Freeze Mode Spectral;
    // eco = Quality Eco (half-size FFT, latched when a capture starts from silence);
    // rtSec = the reverb's decay time (-60 dB), used for the release tail.
    void tick(bool engaged, bool eco, float rtSec)
    {
        if (!engaged && !run_ && !capturing_) return;   // idle: nothing to do
        rtSec = std::min(std::max(rtSec, 0.5f), 40.0f);
        if (rtSec != rtSet_) { rtSet_ = rtSec; relCoef_ = (float)std::pow(10.0, -3.0 / ((double)rtSec * (double)sr_)); }
        if (engaged)
        {
            if (hold_ || capturing_ || pendingFadeIn_) return;
            capturing_ = true;
            if (!run_)
            {
                n_ = eco ? nMax_ / 2 : nMax_;
            freshPh_ = true;   // the first frame of this run draws random phases
                h_ = n_ / 2; shift_ = n_ == nMax_ ? 0 : 1;
                s_ = 0; hopPos_ = 0; credit_ = 0; units_ = 0; nTasks_ = 0;
                capStart_ = 0;
            }
            else capStart_ = s_ + (uint64_t)((h_ - hopPos_) % h_);   // next hop boundary
        }
        else
        {
            hold_ = false;
            pendingFadeIn_ = false;
            capturing_ = false;   // a capture still running is dropped (nothing of it plays yet)
        }
    }

    // One sample of the reverb's wet output, in place.
    inline void process(float& l, float& r)
    {
        if (hopPos_ == 0) boundary();
        if (!run_ && !capturing_) return;   // the run ended at this boundary
        if (capturing_ && s_ >= capStart_)
        {
            const uint64_t i = s_ - capStart_;
            if (i < (uint64_t)(2 * n_)) { cap_[0][(size_t)i] = l; cap_[1][(size_t)i] = r; }
        }
        float sl = 0.0f, sr = 0.0f;
        if (run_)
        {
            const size_t i = (size_t)(s_ & (uint64_t)(2 * n_ - 1));
            sl = ring_[0][i]; sr = ring_[1][i];
            ring_[0][i] = 0.0f; ring_[1][i] = 0.0f;
        }
        if (hold_)
        {
            pS_ = std::min(1.0f, pS_ + fadeStep_);
            pL_ = std::min(1.0f, pL_ + fadeStep_);
            gS_ = sinQ(pS_) * kNorm;
        }
        else
        {
            pL_ = std::max(0.0f, pL_ - fadeStep_);
            gS_ *= relCoef_;
        }
        if (pL_ > 0.0f || gS_ > 0.0f)
        {
            const float gl = sinQ(1.0f - pL_) * kNorm;
            l = l * gl + sl * gS_;
            r = r * gl + sr * gS_;
        }
        credit_ += units_;
        while (credit_ >= h_) { credit_ -= h_; work(); }
        ++s_;
        if (++hopPos_ == h_) hopPos_ = 0;
    }

    int fftSize() const { return n_; }

private:
    enum TaskType { kAnaFill, kFirst, kStage, kAnaAcc, kFinal, kClear, kSynFill, kOla };
    struct Task { int type, arg, units; };

    // sin(p pi / 2) for p in [0, 1] (Taylor to x^7, x kNorm: 1 at p = 1, exactly 0 at p = 0).
    static constexpr float kNorm = 1.0001569f;
    static inline float sinQ(float p)
    {
        const float x = p * 1.57079632679f, x2 = x * x;
        return x * (1.0f + x2 * (-1.0f / 6.0f + x2 * (1.0f / 120.0f + x2 * (-1.0f / 5040.0f))));
    }

    void addTask(int type, int arg, int units) { tasks_[nTasks_++] = Task{type, arg, units}; units_ += units; }
    void addFft()
    {
        addTask(kFirst, 0, n_ / (2 * kBfUnit));
        for (int h = 4; h < n_; h <<= 1) addTask(kStage, h, n_ / (2 * kBfUnit));
    }

    void boundary()
    {
        while (task_ < nTasks_) work();   // never needed (credit = units after a hop); a safety net
        nTasks_ = 0; task_ = 0; unit_ = 0; units_ = 0; credit_ = 0;

        if (pendingFadeIn_)
        {
            // The first frame of the new spectrum starts playing here: glide in from the tail's
            // current level (0 from silence).
            pendingFadeIn_ = false;
            hold_ = true;
            pS_ = gS_ >= 1.0f ? 1.0f : (float)(std::asin((double)gS_) / 1.5707963267948966);
        }
        if (run_ && !hold_ && !capturing_ && pL_ == 0.0f && gS_ < 1.0e-4f)
        {
            run_ = false; gS_ = 0.0f;
            return;
        }
        int k = -1;
        if (capturing_ && s_ >= capStart_) k = (int)((s_ - capStart_) / (uint64_t)h_);
        if (k == 5)
        {
            // Capture complete (finalised during the last hop): the new magnitudes take over.
            capturing_ = false;
            mag_ ^= 1;
            run_ = true;
            pendingFadeIn_ = true;
            k = -1;
        }
        if (run_) { olaBase_ = s_ + (uint64_t)h_; randPh_ = freshPh_; freshPh_ = false; addTask(kSynFill, 0, (n_ / 2 + kBinUnit - 1) / kBinUnit); addFft(); addTask(kOla, 0, n_ / kSmpUnit); }
        if (k >= 2 && k <= 4)
        {
            const int f = k - 2;
            if (f == 0 && !run_) addTask(kClear, 0, (2 * n_) / kSmpUnit);
            addTask(kAnaFill, f, n_ / kSmpUnit);
            addFft();
            addTask(kAnaAcc, f, (n_ / 2 + 1 + kBinUnit - 1) / kBinUnit);
            if (f == kFrames - 1) addTask(kFinal, 0, (n_ / 2 + 1 + kBinUnit - 1) / kBinUnit);
        }
    }

    void work()
    {
        if (task_ >= nTasks_) return;
        const Task& t = tasks_[task_];
        doUnit(t, unit_);
        if (++unit_ >= t.units) { unit_ = 0; ++task_; }
    }

    void doUnit(const Task& t, int u)
    {
        float* re = re_.data();
        float* im = im_.data();
        const int n = n_;
        switch (t.type)
        {
        case kClear:
        {
            const int a = u * kSmpUnit;
            std::memset(ring_[0].data() + a, 0, sizeof(float) * kSmpUnit);
            std::memset(ring_[1].data() + a, 0, sizeof(float) * kSmpUnit);
            break;
        }
        case kAnaFill:
        {
            // Hann (= sine^2) window, written at bit-reversed positions (decimation in time).
            const int a = u * kSmpUnit, off = t.arg * h_;
            const float* cl = cap_[0].data() + off;
            const float* cr = cap_[1].data() + off;
            for (int i = a; i < a + kSmpUnit; ++i)
            {
                const float w = win_[(size_t)(i << shift_)];
                const float wa = w * w;
                const uint32_t p = rev_[(size_t)i] >> shift_;
                re[p] = cl[i] * wa; im[p] = cr[i] * wa;
            }
            break;
        }
        case kFirst:
        {
            // Stages h = 1 and h = 2 as one radix-4 pass (twiddles 1 and -i only).
            const int a = u * 2 * kBfUnit;
            for (int g = a; g < a + 2 * kBfUnit; g += 4)
            {
                const float r0 = re[g] + re[g + 1], i0 = im[g] + im[g + 1];
                const float r1 = re[g] - re[g + 1], i1 = im[g] - im[g + 1];
                const float r2 = re[g + 2] + re[g + 3], i2 = im[g + 2] + im[g + 3];
                const float r3 = re[g + 2] - re[g + 3], i3 = im[g + 2] - im[g + 3];
                re[g] = r0 + r2; im[g] = i0 + i2;
                re[g + 2] = r0 - r2; im[g + 2] = i0 - i2;
                re[g + 1] = r1 + i3; im[g + 1] = i1 - r3;    // + (-i)(r3 + i i3)
                re[g + 3] = r1 - i3; im[g + 3] = i1 + r3;
            }
            break;
        }
        case kStage:
        {
            const int h = t.arg;
            const float* wr = twr_.data() + (h - 4);
            const float* wi = twi_.data() + (h - 4);
            int b = u * kBfUnit;
            const int e = b + kBfUnit;
            while (b < e)
            {
                const int j = b & (h - 1);
                const int len = std::min(h - j, e - b);
                const int base = ((b / h) * 2 * h) + j;
                bfly(re + base, im + base, re + base + h, im + base + h, wr + j, wi + j, len);
                b += len;
            }
            break;
        }
        case kAnaAcc:
        {
            // X = FFT(l) + i FFT(r): split with the conjugate-symmetric parts, accumulate power.
            const int a = u * kBinUnit, e = std::min(a + kBinUnit, n / 2 + 1);
            float* al = acc_[0].data();
            float* ar = acc_[1].data();
            const bool first = t.arg == 0;
            for (int k = a; k < e; ++k)
            {
                const int m = (n - k) & (n - 1);
                const float xr = re[k], xi = im[k], yr = re[m], yi = im[m];
                const float lr = xr + yr, li = xi - yi, rr = xi + yi, ri = xr - yr;
                const float pl = 0.25f * (lr * lr + li * li), pr = 0.25f * (rr * rr + ri * ri);
                al[k] = first ? pl : al[k] + pl;
                ar[k] = first ? pr : ar[k] + pr;
            }
            break;
        }
        case kFinal:
        {
            // Magnitude for the resynthesis: sqrt(mean power) x sqrt(N / sum(Hann^2)) / N
            // (Parseval: the random-phase frame then has the window's mean square; the sine
            // synthesis windows at 50 % overlap sum to 1 in power). DC and Nyquist stay 0.
            const int a = u * kBinUnit, e = std::min(a + kBinUnit, n / 2 + 1);
            const float g = 1.0f / ((float)n * std::sqrt((float)kFrames * 0.375f));
            float* ml = magB().data(0);
            float* mr = magB().data(1);
            for (int k = a; k < e; ++k)
            {
                const bool edge = k == 0 || k == n / 2;
                ml[k] = edge ? 0.0f : std::sqrt(acc_[0][(size_t)k]) * g;
                mr[k] = edge ? 0.0f : std::sqrt(acc_[1][(size_t)k]) * g;
            }
            break;
        }
        case kSynFill:
        {
            // conj(Z), Z = A + i B (A, B Hermitian: L / R spectra with random phases), at
            // bit-reversed positions; the forward FFT then gives N (a - i b).
            const int a = u * kBinUnit, e = std::min(a + kBinUnit, n / 2);
            const float* ml = magA().data(0);
            const float* mr = magA().data(1);
            if (u == 0)
            {
                const uint32_t p0 = rev_[0] >> shift_, pn = rev_[(size_t)(n / 2)] >> shift_;
                re[p0] = im[p0] = 0.0f; re[pn] = im[pn] = 0.0f;
            }
            uint16_t* pa = ph_[0].data();
            uint16_t* pb = ph_[1].data();
            for (int k = std::max(a, 1); k < e; ++k)
            {
                uint32_t x = rng_;
                x ^= x << 13; x ^= x >> 17; x ^= x << 5;
                rng_ = x;
                int ia, ib;
                if (randPh_) { ia = (int)(x & (kPhases - 1)); ib = (int)((x >> 10) & (kPhases - 1)); }
                else
                {
                    // pi k + (+-90 deg) + (-11..+11 deg), in table steps (1024 = 360 deg)
                    const int rot = (k & 1) ? kPhases / 2 : 0;
                    ia = (pa[k] + rot + ((x & 1u) ? kPhases / 4 : 3 * kPhases / 4) + (int)((x >> 1) & 63u) - 32) & (kPhases - 1);
                    ib = (pb[k] + rot + ((x & 128u) ? kPhases / 4 : 3 * kPhases / 4) + (int)((x >> 8) & 63u) - 32) & (kPhases - 1);
                }
                pa[k] = (uint16_t)ia; pb[k] = (uint16_t)ib;
                const float Ar = ml[k] * pc_[ia], Ai = ml[k] * ps_[ia];
                const float Br = mr[k] * pc_[ib], Bi = mr[k] * ps_[ib];
                const uint32_t p = rev_[(size_t)k] >> shift_;
                const uint32_t q = rev_[(size_t)(n - k)] >> shift_;
                re[p] = Ar - Bi; im[p] = -(Ai + Br);
                re[q] = Ar + Bi; im[q] = Ai - Br;
            }
            break;
        }
        case kOla:
        {
            // a = re, b = -im (already 1/N scaled); sine window; added at the next hop's start.
            const int a = u * kSmpUnit;
            const uint64_t base = olaBase_;
            const uint32_t mask = (uint32_t)(2 * n - 1);
            float* ol = ring_[0].data();
            float* orr = ring_[1].data();
            for (int i = a; i < a + kSmpUnit; ++i)
            {
                const float w = win_[(size_t)(i << shift_)];
                const uint32_t p = (uint32_t)((base + (uint64_t)i) & mask);
                ol[p] += re[i] * w;
                orr[p] -= im[i] * w;
            }
            break;
        }
        default: break;
        }
    }

    // Radix-2 butterflies of one group run: a' = a + w b, b' = a - w b.
    static inline void bfly(float* __restrict ar, float* __restrict ai, float* __restrict br, float* __restrict bi,
                            const float* __restrict wr, const float* __restrict wi, int len)
    {
        for (int k = 0; k < len; ++k)
        {
            const float tr = br[k] * wr[k] - bi[k] * wi[k];
            const float ti = br[k] * wi[k] + bi[k] * wr[k];
            br[k] = ar[k] - tr; bi[k] = ai[k] - ti;
            ar[k] = ar[k] + tr; ai[k] = ai[k] + ti;
        }
    }

    struct MagRef
    {
        std::vector<float>* m;
        float* data(int c) { return m[c].data(); }
    };
    MagRef magA() { return MagRef{mag_ ? magB_ : magA_}; }   // playing
    MagRef magB() { return MagRef{mag_ ? magA_ : magB_}; }   // being captured

    float sr_ = 44100.0f;
    int nMax_ = 8192, logMax_ = 13, n_ = 8192, h_ = 4096, shift_ = 0;
    std::vector<float> re_, im_, win_, twr_, twi_;
    std::vector<uint32_t> rev_;
    std::vector<float> ring_[2], cap_[2], acc_[2], magA_[2], magB_[2];
    std::vector<uint16_t> ph_[2];                  // phase of each bin (table index), L / R
    bool freshPh_ = true, randPh_ = true;
    int mag_ = 0;
    float pc_[kPhases] = {}, ps_[kPhases] = {};

    bool run_ = false, capturing_ = false, hold_ = false, pendingFadeIn_ = false;
    float pL_ = 0.0f, pS_ = 0.0f, gS_ = 0.0f, fadeStep_ = 1.0f / 26460.0f;
    float relCoef_ = 0.9999f, rtSet_ = -1.0f;
    uint64_t s_ = 0, capStart_ = 0, olaBase_ = 0;
    int hopPos_ = 0, credit_ = 0, units_ = 0;
    Task tasks_[40] = {};
    int nTasks_ = 0, task_ = 0, unit_ = 0;
    uint32_t rng_ = 0x9E3779B9u;
};

} // namespace nebula
