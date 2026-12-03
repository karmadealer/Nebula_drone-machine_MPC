// Nebula - 1.15 Grain stage: a granular cloud fed from the drone itself (Phase 21).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Sits on the synth bus after Low Cut / Air / Colour and before the tape, like the Colour stage.
// Nebula skips it entirely while Grain Mix is 0 (the default) and its dry / wet ramp has ended, so
// projects and programs without Grain stay bit-exact.
//
// Signal flow (own design; textbook granular synthesis, no third-party code):
//   bus L/R -> mono sum -> circular buffer (>= 3 s, power of two; Grain Freeze stops writing it)
//   grains: Hann window (1024-point table, linear interpolation) x buffer read (linear
//   interpolation, 32.32 fixed-point position, pitch ratio 1 / 2 / 1.5 / 0.5, forwards or
//   backwards) -> equal-power pan (Grain Spread) -> wet L/R
//   out = dry x cos(m pi/2) + wet x sin(m pi/2), m = Grain Mix (gains ramp over 128 samples).
// Scheduling: one grain every 1 / Density s (+-30 % jitter), length Grain Size (+-15 %), start
//   position Spray x up to 1 s further back; every random number is a counter hash of (evolution
//   seed, grain number, field), so a render is reproducible. Read positions never come closer
//   than the grain's own span to the write head and never reach data older than what was
//   recorded since the stage switched on (or about to be overwritten), whether or not the buffer
//   is frozen: no grain ever reads across a discontinuity.
// Level: a grain is scaled by 1 / sqrt(0.375 x overlap) (0.375 = mean of Hann^2), overlap =
//   Density x Size (>= 1, <= pool), so the cloud's RMS stays close to the dry bus.
// Real time: buffer allocated in prepare(), grain pool fixed (48); process() allocates nothing.
//   Pool by Quality: Eco 12, Normal 32, High 48 grains (a full pool skips new grains).
// Control: settings are latched on the absolute 128-sample grid (tick), so the output does not
//   depend on the host's block size.
#pragma once

#include "dsp/math.h"
#include "NebulaEvolve.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace nebula {

struct GrainCloud
{
    static constexpr int kMaxGrains = 48;
    static constexpr int kPoolEco = 12, kPoolNormal = 32, kPoolHigh = 48;
    static constexpr int kTick = 128;
    static constexpr int kWin = 1024;              // window table points (+1 guard)
    static constexpr int kNear = 4;                // samples kept from the write head
    static constexpr int kFar = kTick + 512;       // samples kept from the oldest data
    static constexpr float kSprayMaxSec = 1.0f;

    // ---- targets (set per block by Nebula::readParams, latched at the next tick) ----------
    float mixT = 0.0f;          // 0..1
    float muteG = 1.0f;         // 1.60 Mute Grain: the layer's gain (fades 1 <-> 0)
    float sizeMsT = 120.0f;     // 20..500 ms
    float densT = 12.0f;        // grains per second, 1..40
    int pitchT = 0;             // 0: 0 st, 1: +12, 2: +7, 3: -12, 4: random of these
    float sprayT = 0.2f, spreadT = 0.6f, revT = 0.0f;   // 0..1
    bool freezeT = false;
    int poolT = kPoolNormal;
    uint32_t seedT = 0;

    // ---- 1.19 (Phase 26) modulation from Nebula's mod matrix / Express ----------------------
    // One entry per 128-sample tick, written by Nebula on its control grid (ring indexed by the
    // absolute tick number), read when the tick latches the settings: block-size independent.
    // modRing null (Nebula FX) or all offsets 0 = the 1.18 arithmetic exactly. Scaling: Mix /
    // Spray + 0.6 x mod (like Shimmer), Size / Dens x 2^(2 x mod) (+-2 octaves at full depth).
    struct Mod { float mix = 0.0f, size = 0.0f, dens = 0.0f, spray = 0.0f; };
    const Mod* modRing = nullptr;
    uint32_t modMask = 0;
    bool modOn = false;         // a route targets Grain Mix: run the stage even at Grain Mix 0

    void prepare(float sr)
    {
        sr_ = sr;
        int n = 1;
        while ((float)n < 3.0f * sr) n <<= 1;
        if (n != size_)
        {
            size_ = n; mask_ = (uint32_t)(n - 1);
            buf_.assign((size_t)n + 1, 0.0f);       // +1: guard copy of buf_[0] for the interpolation
        }
        if (win_[kWin / 2] == 0.0f)
            for (int i = 0; i <= kWin; ++i) win_[i] = 0.5f - 0.5f * std::cos(6.283185307f * (float)i / (float)kWin);
    }

    void reset()
    {
        n_ = 0; filled_ = 0; wpos_ = 0; active_ = false;
        dG_ = 1.0f; wG_ = 0.0f; left_ = 0;
        nextAt_ = 0.0; count_ = 0;
    }

    // Hard reset: settings as they are now, no ramp (a project opens with its Grain Mix).
    void snap(uint64_t clock)
    {
        latch(clock);
        dG_ = dT_; wG_ = wT_; left_ = 0;
        active_ = mix_ > 0.0f;
        nextAt_ = (double)clock;
    }

    bool needsRun() const { return active_ || mixT > 0.0f || modOn; }
    bool active() const { return active_; }
    int grains() const { return n_; }
    bool frozen() const { return freeze_; }

    // L/R in place; clock = absolute sample index of L[0].
    void process(float* L, float* R, int n, uint64_t clock)
    {
        int o = 0;
        while (o < n)
        {
            const uint64_t c = clock + (uint64_t)o;
            if ((c % kTick) == 0) tick(c);
            const int m = std::min(n - o, kTick - (int)(c % kTick));
            if (active_) segment(L + o, R + o, m, c);
            o += m;
        }
    }

private:
    struct Grain
    {
        uint64_t pos = 0;      // buffer position, 32.32 fixed point (wraps with the mask)
        uint64_t inc = 0;      // per-sample step (two's complement for reverse)
        uint32_t wph = 0, winc = 0;
        int left = 0;          // samples to go
        int start = 0;         // first sample inside the current segment (new grains)
        float gl = 0.0f, gr = 0.0f;
    };

    static float oct2(float m) { return std::exp2(std::min(2.0f, std::max(-2.0f, 2.0f * m))); }

    void latch(uint64_t c)
    {
        float mx = mixT, sz = sizeMsT, dn = densT, sp = sprayT;
        if (modRing != nullptr)
        {
            const Mod& md = modRing[(uint32_t)(c / kTick) & modMask];
            if (md.mix != 0.0f) mx += 0.6f * md.mix;
            if (md.size != 0.0f) sz *= oct2(md.size);
            if (md.dens != 0.0f) dn *= oct2(md.dens);
            if (md.spray != 0.0f) sp += 0.6f * md.spray;
        }
        mix_ = std::min(1.0f, std::max(0.0f, mx)) * muteG;   // 1.60 Mute Grain (x 1: the same bits)
        sizeMs_ = std::min(500.0f, std::max(20.0f, sz));
        dens_ = std::min(40.0f, std::max(1.0f, dn));
        pitch_ = std::min(4, std::max(0, pitchT));
        spray_ = std::min(1.0f, std::max(0.0f, sp));
        spread_ = std::min(1.0f, std::max(0.0f, spreadT));
        rev_ = std::min(1.0f, std::max(0.0f, revT));
        freeze_ = freezeT;
        pool_ = std::min(kMaxGrains, std::max(1, poolT));
        seed_ = seedT;
        if (mix_ != mixSet_)
        {
            mixSet_ = mix_;
            dT_ = std::cos(mix_ * 1.5707963f);
            wT_ = std::sin(mix_ * 1.5707963f);
            if (mix_ == 0.0f) { dT_ = 1.0f; wT_ = 0.0f; }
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
        if (!active_ && mix_ > 0.0f)
        {
            active_ = true;
            n_ = 0; filled_ = 0;
            nextAt_ = (double)c;
        }
        else if (active_ && mix_ == 0.0f && wG_ == 0.0f && left_ == 0)
        {
            active_ = false; n_ = 0;
        }
    }

    float rnd(int field) const { return EvoLanes::hashRnd(seed_, 60 + field, (int64_t)count_); }   // [-1, 1)
    float rnd01(int field) const { return 0.5f * (rnd(field) + 1.0f); }                             // [0, 1)

    // One grain starting at segment sample k (head = write index of that sample).
    void spawn(int k, uint32_t head, uint32_t filled)
    {
        static const float kRatio[4] = {1.0f, 2.0f, 1.4983071f, 0.5f};
        const int sel = pitch_ < 4 ? pitch_ : std::min(3, (int)(rnd01(0) * 4.0f));
        const float ratio = kRatio[sel];
        const bool back = rnd01(1) < rev_;
        const int len = std::max(64, (int)(sizeMs_ * 0.001f * sr_ * (1.0f + 0.15f * rnd(2))));
        const float span = ratio * (float)len;
        // Nearest start (distance behind the head): a forward grain must not reach the head even
        // if it stays where it is (Freeze); a reverse one moves away from it.
        const float dMin = (back ? 0.0f : span) + (float)kNear;
        // Oldest sample read, relative to the head at the start: forward = the start, reverse =
        // start + span. It must have been recorded, and stay clear of the samples the head will
        // overwrite while the grain plays (len) plus one segment written ahead.
        const float oldMax = std::min((float)(size_ - len - kFar), (float)filled - 2.0f);
        const float dMax = oldMax - (back ? span : 0.0f);
        if (dMax < dMin) return;
        const float d = std::min(dMax, dMin + spray_ * rnd01(3) * kSprayMaxSec * sr_);
        Grain& g = g_[n_++];
        const double startPos = (double)head - (double)d;
        const double ip = std::floor(startPos);
        g.pos = ((uint64_t)((uint32_t)(int64_t)ip & mask_) << 32) + (uint64_t)((startPos - ip) * 4294967296.0);
        const uint64_t inc = (uint64_t)((double)ratio * 4294967296.0);
        g.inc = back ? (uint64_t)0 - inc : inc;
        g.winc = (uint32_t)(4294967295.0 / (double)len);
        g.wph = 0;
        g.left = len;
        g.start = k;
        // Level: 1 / sqrt(0.375 x overlap); equal-power pan, centre = 1 on both sides.
        const float ov = std::min((float)pool_, std::max(1.0f, dens_ * sizeMs_ * 0.001f));
        const float norm = 1.0f / std::sqrt(0.375f * ov);
        const float th = (1.0f + spread_ * rnd(4)) * 0.78539816f;
        g.gl = norm * 1.41421356f * std::cos(th);
        g.gr = norm * 1.41421356f * std::sin(th);
    }

    void segment(float* L, float* R, int m, uint64_t c)
    {
        // 1. Record (the whole segment first: grains only read behind their start's head).
        const uint32_t head0 = wpos_, filled0 = filled_;
        float* b = buf_.data();
        if (!freeze_)
        {
            for (int i = 0; i < m; ++i)
            {
                const uint32_t w = (wpos_ + (uint32_t)i) & mask_;
                b[w] = 0.5f * (L[i] + R[i]);
                if (w == 0) b[size_] = b[0];
            }
            wpos_ = (wpos_ + (uint32_t)m) & mask_;
            filled_ = std::min((uint32_t)size_, filled_ + (uint32_t)m);
        }
        // 2. New grains on the absolute clock.
        const double end = (double)(c + (uint64_t)m);
        while (nextAt_ < end)
        {
            const int k = std::max(0, (int)((double)nextAt_ - (double)c));
            if (n_ < pool_)
            {
                const uint32_t head = freeze_ ? head0 : ((head0 + (uint32_t)k) & mask_);
                const uint32_t fl = freeze_ ? filled0 : std::min((uint32_t)size_, filled0 + (uint32_t)k);
                spawn(k, head, fl);
            }
            nextAt_ += (double)(sr_ / dens_) * (1.0 + 0.3 * (double)rnd(5));
            ++count_;
        }
        if (n_ == 0 && left_ == 0 && wG_ == 0.0f) return;
        // 3. Grains -> wet.
        float wl[kTick], wr[kTick];
        std::memset(wl, 0, sizeof(float) * (size_t)m);
        std::memset(wr, 0, sizeof(float) * (size_t)m);
        // Grains stay in spawn order (finished ones are removed by compaction), so the wet sum
        // adds them in the same order whatever the segment boundaries (block-size independent).
        int keep = 0;
        for (int j = 0; j < n_; ++j)
        {
            Grain& g = g_[j];
            const int k1 = std::min(m, g.start + g.left);
            uint64_t pos = g.pos; uint32_t wph = g.wph;
            const uint64_t inc = g.inc; const uint32_t winc = g.winc;
            const float gl = g.gl, gr = g.gr;
            for (int k = g.start; k < k1; ++k)
            {
                const uint32_t wi = wph >> 22;
                const float wf = (float)(wph & 0x3FFFFFu) * (1.0f / 4194304.0f);
                const float w = win_[wi] + (win_[wi + 1] - win_[wi]) * wf;
                const uint32_t bi = (uint32_t)(pos >> 32) & mask_;
                const float bf = (float)(uint32_t)pos * (1.0f / 4294967296.0f);
                const float s = (b[bi] + (b[bi + 1] - b[bi]) * bf) * w;
                wl[k] += s * gl; wr[k] += s * gr;
                pos += inc; wph += winc;
            }
            g.left -= k1 - g.start;
            g.pos = pos; g.wph = wph; g.start = 0;
            if (g.left > 0) { if (keep != j) g_[keep] = g; ++keep; }
        }
        n_ = keep;
        // 4. Dry / wet.
        for (int i = 0; i < m; ++i)
        {
            if (left_ > 0)
            {
                if (--left_ == 0) { dG_ = dT_; wG_ = wT_; }
                else { dG_ += dStep_; wG_ += wStep_; }
            }
            L[i] = L[i] * dG_ + wl[i] * wG_;
            R[i] = R[i] * dG_ + wr[i] * wG_;
        }
    }

    float sr_ = 44100.0f;
    std::vector<float> buf_;
    int size_ = 0;
    uint32_t mask_ = 0, wpos_ = 0, filled_ = 0;
    float win_[kWin + 1] = {};
    Grain g_[kMaxGrains];
    int n_ = 0;
    bool active_ = false;
    // Latched settings.
    float mix_ = 0.0f, sizeMs_ = 120.0f, dens_ = 12.0f, spray_ = 0.2f, spread_ = 0.6f, rev_ = 0.0f;
    int pitch_ = 0, pool_ = kPoolNormal;
    bool freeze_ = false;
    uint32_t seed_ = 0;
    // Dry / wet gains, targets, ramp.
    float mixSet_ = -1.0f, dT_ = 1.0f, wT_ = 0.0f, dG_ = 1.0f, wG_ = 0.0f, dStep_ = 0.0f, wStep_ = 0.0f;
    int left_ = 0;
    double nextAt_ = 0.0;
    uint64_t count_ = 0;
};

} // namespace nebula
