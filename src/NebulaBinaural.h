// Nebula - binaural headphone space (shared by Nebula 1.41+ and Nebula FX 1.10+).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original code by KD for Nebula.
//
// A pan position becomes an azimuth for headphones. Woodworth's spherical head (radius 8.75 cm):
// the far ear hears the mid signal (a / c)(theta + sin theta) later (up to 0.66 ms) and through a
// head-shadow low-pass (20 kHz in front down to ~1.8 kHz at the side) a little quieter; the near ear
// a little louder. Depth (3D Depth) scales both. tick() sets the targets once per control chunk,
// the caller ramps the delays across it (begin() + ear() per sample: no zipper). The side signal
// is the caller's (Nebula keeps its width stage around it).
//
// Moved here from Nebula.cpp in Nebula 1.44 / Nebula FX 1.10, the same arithmetic in the same order:
// Nebula's output is bit for bit the 1.41 one (tests/regressq.cpp, programs 143-144).
//
// 1.45 FRONT / BACK: interaural time and level differences are the same for a source in front and its
// mirror image behind (the "cone of confusion"); what tells them apart is the outer ear, whose shape
// shadows the highs of sounds from behind. A cheap pinna-like cue, no measured HRTF: rear (0 = in front
// or at the side, 1 = straight behind) cuts the mid signal above a corner that moves from 6 kHz down to
// 3 kHz as the source goes round (one-pole high shelf, up to 0.65 = -9 dB, x Depth), before the ear
// delays, so both ears hear it. rear 0 (or Depth 0) skips it: the 1.44 output, bit for bit.
#pragma once

#include <cmath>
#include <cstring>

namespace nebula {

struct Binaural
{
    float ring[128] = {};          // mid signal history
    int w = 0;
    float d0[2] = {}, d1[2] = {};  // ear delays (samples) at the chunk start / end
    float a[2] = {1.0f, 1.0f}, g[2] = {1.0f, 1.0f}, lp[2] = {};
    float dd[2] = {};              // per-sample delay steps of the current chunk (begin())
    float r0 = 0.0f, r1 = 0.0f, dr = 0.0f;   // 1.45 rear cut depth at the chunk start / end, its step
    float aR = 0.0f, lpR = 0.0f;              // 1.45 shelf corner coefficient and low-pass state
    bool rOn = false;

    // Switched on: no history, ears at rest.
    void enable()
    {
        std::memset(ring, 0, sizeof ring);
        lp[0] = lp[1] = 0.0f;
        d0[0] = d0[1] = d1[0] = d1[1] = 0.0f;
        r0 = r1 = 0.0f; lpR = 0.0f;   // 1.45
    }

    // Once per control chunk: pan -1 .. +1 (already scaled to the azimuth range: +-1 = the side),
    // depth 0 .. 1, rear 0 .. 1 (1.45: how far behind the head). on = false only moves the ramps on.
    void tick(bool on, float pan, float depth, float sr, float rear = 0.0f)
    {
        d0[0] = d1[0]; d0[1] = d1[1];
        r0 = r1;
        if (!on) return;
        rear = rear < 0.0f ? 0.0f : (rear > 1.0f ? 1.0f : rear);
        r1 = 0.65f * rear * depth;
        if (r1 > 0.0f) aR = 1.0f - std::exp(-6.2831853f * (6000.0f - 3000.0f * rear) / sr);
        const float th = pan * 1.5707963f;
        const float an = std::fabs(th), s = std::sin(an);
        const float itd = (0.0875f / 343.0f) * (an + s) * depth * sr;   // samples
        const int fe = th > 0.0f ? 0 : 1;   // a source on the right: the left ear is far
        d1[fe] = itd < 0.0f ? 0.0f : (itd > 120.0f ? 120.0f : itd); d1[1 - fe] = 0.0f;
        const float fc = std::exp(std::log(20000.0f) + depth * s * (std::log(1800.0f) - std::log(20000.0f)));
        // No shadow while the cutoff is above the top of the band (in front): the far ear passes as is.
        a[fe] = fc >= 0.45f * sr ? 1.0f : 1.0f - std::exp(-6.2831853f * fc / sr);
        a[1 - fe] = 1.0f;
        g[fe] = 1.0f - 0.25f * depth * s; g[1 - fe] = 1.0f + 0.1f * depth * s;
    }

    // Before a run of samples inside a chunk of chunkLen samples.
    void begin(float chunkLen)
    {
        dd[0] = (d1[0] - d0[0]) / chunkLen; dd[1] = (d1[1] - d0[1]) / chunkLen;
        dr = (r1 - r0) / chunkLen; rOn = r0 != 0.0f || r1 != 0.0f;   // 1.45
    }

    // One sample: the mid signal m at ramp position t (1 .. chunkLen) -> the two ears.
    void ear(float m, float t, float out[2])
    {
        if (rOn)   // 1.45 rear cue: high shelf down by r on the mid signal (skipped while in front)
        {
            lpR += aR * (m - lpR);
            m = lpR + (1.0f - (r0 + dr * t)) * (m - lpR);
        }
        else lpR = m;   // in front: the shelf's state follows the signal, so a cue fades in without a step
        w = (w + 1) & 127;
        ring[w] = m;
        for (int e = 0; e < 2; ++e)
        {
            const float d = d0[e] + dd[e] * t;
            float x;
            if (d <= 0.0f) x = m;
            else
            {
                const int di = (int)d; const float f = d - (float)di;
                const float a0 = ring[(w - di) & 127], a1 = ring[(w - di - 1) & 127];
                x = a0 + f * (a1 - a0);
            }
            lp[e] += a[e] * (x - lp[e]);
            out[e] = lp[e] * g[e];
        }
    }
};

} // namespace nebula
