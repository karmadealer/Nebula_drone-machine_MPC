// Nebula 1.40 - Looper / resampler: records N bars of the synth bus and plays them back with
// varispeed and reverse, into the bus before the Grain cloud (Loop Grain opens the cloud).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original code by KD for Nebula.
//
// Signal flow (Nebula::process, after Colour, before Grain):
//   bus --(record: the take, Loop Bars long)--> buffer (stereo, kMaxSec, allocated in prepare())
//   bus += buffer read at pos (linear interpolation) x Loop Level x gain glide (20 ms)
//
// 1.43: the take is stored as 16-bit integers (int16, stereo interleaved) instead of 32-bit floats:
// 64 s in the memory 32 s took (about 11.3 MB at 44.1 kHz, 12.3 MB at 48 kHz). Scaling: +-4.0 (12 dB
// above full scale: the bus before the Master can exceed 1.0) maps to +-32767, so one step is
// 1.2e-4 and the rounding error is about -89 dB below full scale (RMS), under the hiss of tape, noise
// layer and reverb that the bus already carries; anything beyond +-4.0 is clipped (never reached by
// the factory programs). Rounded to nearest, without dither: dither would add a constant noise floor
// to every take (and to takes of takes, generation after generation) and would turn recorded digital
// silence into hiss; plain rounding keeps silence silent and its error is correlated with the signal
// only on tails below about -70 dBFS, where the reverb already masks it.
// Allocation stays in prepare() (not "when the looper is first switched on"): screen and Q-Link
// parameter writes arrive on the audio thread (docs/host-contract.md, Threads), so an allocation
// there would run in real time, and the MPC locks its memory and checks it when the plugin loads
// (host-contract.md, pitfalls: no large allocations at run time). A late allocation could fail or
// page in the middle of a performance; one in prepare() is accounted for when the plugin loads.
// States: Empty -> (LOOP REC, or Loop On with nothing recorded) Wait (until the next bar while the
// MPC plays, else at once) -> Rec (length + 10 ms) -> the last 10 ms are crossfaded into the start
// (a seamless seam) -> Play (Loop On) or Stop (Loop Off, the take kept). While a take records the
// old one does not play (the buffer is rewritten); the take holds everything on the bus at that
// point: drone, stars, water and the previous loop (resampling: what you heard before Rec).
// Varispeed: Loop Speed 25 .. 200 % (tape-like: the pitch moves with it), glided per sample; Loop
// Rev plays backwards. No allocation, locks or I/O in process(); idle = skipped entirely.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace nebula {

class Looper
{
public:
    enum State { kEmpty = 0, kWait, kRec, kPlay, kStop };
    static constexpr float kMaxSec = 64.0f;          // longest take (1.43: 16 bars down to 60 BPM in 4/4; 1.40: 32 s)
    static constexpr float kToI = 32767.0f / 4.0f;   // 1.43 int16 storage: +-4.0 = +-32767
    static constexpr float kToF = 4.0f / 32767.0f;
    static constexpr float kXfadeSec = 0.010f;

    // UI / prepare thread.
    void prepare(float sr)
    {
        sr_ = sr;
        frames_ = (int)(kMaxSec * sr) + 1;
        buf_.assign((size_t)frames_ * 2, (int16_t)0);
        xf_ = std::max(16, (int)(kXfadeSec * sr));
        gainStep_ = 1.0f / (0.020f * sr);
        reset();
    }
    void reset() { state_ = kEmpty; len_ = pend_ = old_ = 0; pos_ = 0.0; recPos_ = 0; gain_ = 0.0f; spd_ = 1.0; }

    // Per block: settings. on = Loop switch, level 0..1, speed 0.25..2, rev.
    void set(bool on, float level, float speed, bool rev)
    {
        on_ = on; level_ = level; spdT_ = (double)speed * (rev ? -1.0 : 1.0);
        if (!on && state_ == kPlay) state_ = kStop;
        if (on && state_ == kStop) { state_ = kPlay; }
    }
    // A new take: wait for the bar (barIn = samples to the next bar start, < 0 = start now).
    void arm(int lenFrames, int barIn)
    {
        pend_ = std::max(64, std::min(lenFrames, frames_ - xf_ - 1));   // applied when Rec starts
        wait_ = barIn < 0 ? 0 : barIn;
        recPos_ = 0;
        state_ = kWait;
    }
    State state() const { return state_; }
    bool hasTake() const { return state_ == kPlay || state_ == kStop; }
    bool needsRun() const { return state_ == kWait || state_ == kRec || state_ == kPlay || gain_ > 0.0f; }
    int length() const { return len_; }

    // L/R in place (the bus).
    void process(float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (state_ == kWait)
            {
                if (wait_ > 0) --wait_;
                if (wait_ == 0) { state_ = kRec; recPos_ = 0; old_ = len_; len_ = pend_; }
            }
            if (state_ == kRec)
            {
                buf_[(size_t)recPos_ * 2] = q(L[i]);
                buf_[(size_t)recPos_ * 2 + 1] = q(R[i]);
                if (++recPos_ >= len_ + xf_) finishTake();
            }
            // Playback gain: up while playing, down otherwise (a take that records fades out first).
            const float gT = state_ == kPlay ? level_ : 0.0f;
            if (gain_ != gT) gain_ = gain_ < gT ? std::min(gT, gain_ + gainStep_) : std::max(gT, gain_ - gainStep_);
            if (gain_ > 0.0f && len_ > 0)
            {
                // While a new take starts the old one fades out (20 ms) at its own length.
                const int ln = state_ == kRec && old_ > 0 ? old_ : len_;
                if (pos_ >= (double)ln) pos_ = std::fmod(pos_, (double)ln);
                spd_ += 0.0005 * (spdT_ - spd_);
                const int i0 = (int)pos_;
                const float f = (float)(pos_ - (double)i0);
                const int i1 = i0 + 1 >= ln ? 0 : i0 + 1;
                const int16_t* a = &buf_[(size_t)i0 * 2];
                const int16_t* b = &buf_[(size_t)i1 * 2];
                const float g = gain_ * kToF;
                const float aL = (float)a[0], aR = (float)a[1];
                L[i] += g * (aL + f * ((float)b[0] - aL));
                R[i] += g * (aR + f * ((float)b[1] - aR));
                pos_ += spd_;
                if (pos_ >= (double)ln) pos_ -= (double)ln;
                if (pos_ < 0.0) pos_ += (double)ln;
                if (pos_ < 0.0 || pos_ >= (double)ln) pos_ = 0.0;
            }
        }
    }

private:
    // The recording ran xf_ samples past the loop: fold them into its start (equal-gain linear
    // crossfade), so the end flows into the start without a click.
    void finishTake()
    {
        for (int k = 0; k < xf_; ++k)
        {
            const float w = (float)(k + 1) / (float)(xf_ + 1);   // 0 .. 1 over the fade
            for (int c = 0; c < 2; ++c)
            {
                int16_t& head = buf_[(size_t)k * 2 + c];
                const float tail = (float)buf_[(size_t)(len_ + k) * 2 + c];
                head = qi(tail * (1.0f - w) + (float)head * w);
            }
        }
        pos_ = spdT_ < 0.0 ? (double)(len_ - 1) : 0.0; spd_ = spdT_; old_ = 0;
        state_ = on_ ? kPlay : kStop;
    }

    // 1.43: float -> int16 (round to nearest, clipped at +-4.0) and an int16-scaled float -> int16.
    static int16_t qi(float v)
    {
        v = std::min(32767.0f, std::max(-32767.0f, v));
        return (int16_t)(v >= 0.0f ? (int)(v + 0.5f) : -(int)(0.5f - v));
    }
    static int16_t q(float x) { return qi(x * kToI); }

    std::vector<int16_t> buf_;
    float sr_ = 44100.0f, level_ = 0.7f, gain_ = 0.0f, gainStep_ = 0.001f;
    int frames_ = 0, len_ = 0, pend_ = 0, old_ = 0, recPos_ = 0, wait_ = 0, xf_ = 441;
    double pos_ = 0.0, spd_ = 1.0, spdT_ = 1.0;
    bool on_ = false;
    State state_ = kEmpty;
};

} // namespace nebula
