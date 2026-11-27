// NebulaMono.h - 1.25 Mono Bass: the lows of the master go mono below Mono Freq.
//
// Mid / side on the master, after the reverb mix and before the DC blocker, master gain and
// limiter: the side signal goes through a 4th-order high-pass (two 2nd-order Butterworth
// sections, Linkwitz-Riley slope, 24 dB / octave) at Mono Freq, the mid is left alone. So below
// Mono Freq both channels carry the same signal (what a club system, a mono sub or a vinyl
// cut wants) and above it the stereo image is the drone's own.
// On / Off crossfades the filtered side in over 20 ms (no click); Mono Freq glides (~50 ms,
// coefficients once per block). Off and faded out = idle(): the caller skips it entirely, so the
// output is bit for bit the 1.24 output. Cost when on: two biquads per sample (mono).
#pragma once
#include <cmath>
#include "dsp/biquad.h"

class MonoBass
{
public:
    void prepare(float sr)
    {
        sr_ = sr;
        mixStep_ = 1.0f / (0.020f * sr);
    }
    // Hard reset (state load, sample-rate change): mix at its value, filters clean.
    void reset(bool on, float hz)
    {
        hp1_.reset(); hp2_.reset();
        mix_ = target_ = on ? 1.0f : 0.0f;
        fc_ = clampHz(hz); setCoefs();
    }
    // Once per block, before the sample loop. Returns false when there is nothing to do (Off and
    // faded out): the caller then skips process() for the whole block.
    bool begin(bool on, float hz, int frames)
    {
        target_ = on ? 1.0f : 0.0f;
        if (mix_ == 0.0f && target_ == 0.0f) return false;
        const float t = clampHz(hz);
        if (mix_ == 0.0f)
        {
            // Starting from fully off: clean filters at the target frequency.
            hp1_.reset(); hp2_.reset();
            fc_ = t; setCoefs();
        }
        else if (fc_ != t)
        {
            const float k = 1.0f - std::exp(-(float)frames / (0.050f * sr_));
            fc_ *= std::pow(t / fc_, k);
            if (std::fabs(fc_ - t) < 0.05f) fc_ = t;
            setCoefs();
        }
        return true;
    }
    inline void process(float& l, float& r)
    {
        if (mix_ != target_)
            mix_ = target_ > mix_ ? std::fmin(target_, mix_ + mixStep_) : std::fmax(target_, mix_ - mixStep_);
        const float m = 0.5f * (l + r), s = 0.5f * (l - r);
        const float h = hp2_.process(hp1_.process(s));
        const float s2 = s + mix_ * (h - s);
        l = m + s2; r = m - s2;
    }

private:
    static float clampHz(float hz) { return hz < 20.0f ? 20.0f : (hz > 500.0f ? 500.0f : hz); }
    void setCoefs()
    {
        const mpc::dsp::BiquadCoeffs c = mpc::dsp::BiquadCoeffs::highpass(sr_, fc_, 0.7071f);
        hp1_.setCoeffs(c); hp2_.setCoeffs(c);
    }
    float sr_ = 44100.0f, mixStep_ = 0.001f;
    float mix_ = 0.0f, target_ = 0.0f, fc_ = 120.0f;
    mpc::dsp::Biquad hp1_, hp2_;
};
