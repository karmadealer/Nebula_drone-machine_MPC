// NebulaRunLine.h - a delay line that reads and writes runs of samples (1.82, CPU; shared with Nebula FX).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original code by KD for Nebula.
//
// The arithmetic of the framework's DelayLine (the same buffer sizes, clamps and interpolation: the same value bit
// for bit), for stages that handle up to kRunMax samples at a time. A run is possible wherever the delay is longer
// than the run: nothing it reads was written inside it. The loops run over plain pointers without a wrap or a
// branch inside, so the compiler vectorises them across time (NEON on arm64, SSE on the desktop build).
//
// at: where the run's first sample stands. A stage that reads before it writes passes 0; one that has written the
// whole run of m samples already (DelayLine's write-then-read order) passes 1 - m.
// Allocation only in prepare().
#pragma once

#include "dsp/math.h"
#include "NebulaSimd.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace nebula {

constexpr int kRunMax = 128;   // the longest run (the FX tick)

class RunLine
{
public:
    // room: samples kept beyond the longest delay (kRunMax for a line written a whole run ahead of its reads).
    void prepare(int maxDelaySamples, int room = 0)
    {
        int size = 16;
        while (size < maxDelaySamples + 2 + room) size <<= 1;
        buf_.assign((size_t)size, 0.0f);
        mask_ = size - 1; maxDelay_ = maxDelaySamples; w_ = 0;
    }
    void reset() { std::fill(buf_.begin(), buf_.end(), 0.0f); w_ = 0; }

    void write(const float* x, int m)
    {
        const int a = std::min(m, mask_ + 1 - w_);
        std::memcpy(&buf_[(size_t)w_], x, sizeof(float) * (size_t)a);
        if (a < m) std::memcpy(&buf_[0], x + a, sizeof(float) * (size_t)(m - a));
        w_ = (w_ + m) & mask_;
    }

    // One delay for the whole run (readLinear() with the same delay m times).
    void read(float delay, int at, float* __restrict y, int m) const
    {
        const float D = limit(delay);
        const int d = (int)D;
        const float f = D - (float)d;
        const int i0 = (w_ + at - d) & mask_;
        if (i0 >= 1 && i0 + m <= mask_ + 1)
        {
            const float* a = &buf_[(size_t)i0]; const float* b = a - 1;
            if (f == 0.0f) std::memcpy(y, a, sizeof(float) * (size_t)m);
            else NEBULA_VEC for (int k = 0; k < m; ++k) y[k] = a[k] + f * (b[k] - a[k]);
            return;
        }
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            const float a = buf_[(size_t)((i0 + k) & mask_)], b = buf_[(size_t)((i0 + k - 1) & mask_)];
            y[k] = a + f * (b - a);
        }
    }

    // A delay per sample (readLinear()). Slow modulation keeps the whole part of the delay for many samples: those
    // read a contiguous stretch.
    void read(const float* __restrict delay, int at, float* __restrict y, int m) const
    {
        int d[kRunMax]; float f[kRunMax];
        const float hi = (float)maxDelay_;
        int moved = 0;
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            float D = delay[k];
            D = D < 1.0f ? 1.0f : D;
            D = D > hi ? hi : D;
            d[k] = (int)D; f[k] = D - (float)d[k];
        }
        NEBULA_VEC for (int k = 0; k < m; ++k) moved |= d[k] ^ d[0];
        for (int k = 0; k < m; )
        {
            int e = moved ? k + 1 : m;
            if (moved) while (e < m && d[e] == d[k]) ++e;
            const int n = e - k, i0 = (w_ + at + k - d[k]) & mask_;
            const float* __restrict ff = f + k; float* __restrict yy = y + k;
            if (i0 >= 1 && i0 + n <= mask_ + 1)
            {
                const float* a = &buf_[(size_t)i0]; const float* b = a - 1;
                NEBULA_VEC for (int j = 0; j < n; ++j) yy[j] = a[j] + ff[j] * (b[j] - a[j]);
            }
            else
                NEBULA_VEC for (int j = 0; j < n; ++j)
                {
                    const float a = buf_[(size_t)((i0 + j) & mask_)], b = buf_[(size_t)((i0 + j - 1) & mask_)];
                    yy[j] = a + ff[j] * (b - a);
                }
            k = e;
        }
    }

    // A fast-moving delay per sample, which the caller keeps inside [1, longest delay] (the pitch shifters' heads).
    void readHead(const float* __restrict delay, int at, float* __restrict y, int m) const
    {
        float a[kRunMax], b[kRunMax], f[kRunMax]; int d[kRunMax];
        NEBULA_VEC for (int k = 0; k < m; ++k) { d[k] = (int)delay[k]; f[k] = delay[k] - (float)d[k]; }
        const float* const buf = buf_.data();
        const int w = w_ + at, mask = mask_;
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            const int i0 = (w + k - d[k]) & mask;
            a[k] = buf[i0]; b[k] = buf[(i0 - 1) & mask];
        }
        NEBULA_VEC for (int k = 0; k < m; ++k) y[k] = a[k] + f[k] * (b[k] - a[k]);
    }

    // A Schroeder allpass of len samples around this line, x in place. In pieces no longer than the delay.
    void allpass(float* __restrict x, int m, int len, float g)
    {
        const int size = mask_ + 1, most = std::max(1, std::min(len, size - len));
        for (int k = 0; k < m; )
        {
            const int r = (w_ - len) & mask_;
            const int n = std::min(std::min(m - k, most), std::min(size - r, size - w_));
            const float* __restrict rd = &buf_[(size_t)r];
            float* __restrict wr = &buf_[(size_t)w_];
            float* __restrict xx = x + k;
            NEBULA_VEC for (int j = 0; j < n; ++j)
            {
                const float buf = rd[j];
                const float v = xx[j] - g * buf;
                wr[j] = mpc::dsp::flushDenormal(v);
                xx[j] = buf + g * v;
            }
            w_ = (w_ + n) & mask_;
            k += n;
        }
    }

private:
    float limit(float d) const { return d < 1.0f ? 1.0f : (d > (float)maxDelay_ ? (float)maxDelay_ : d); }

    std::vector<float> buf_;
    int mask_ = 0, maxDelay_ = 0, w_ = 0;
};

} // namespace nebula
