// NebulaPulse.h - 1.26 Pulse: a tempo-synced gate / tremolo on the drone bus.
//
// Where: on the drone bus (voices, chord tones, stars, layers) at the start of the FX chain,
// before the tape, ensemble, delay and reverb, so the echoes and the reverb tail ring through
// the gaps. Gain per sample: g = 1 - Amt * (1 - shape(phase)), then a 2 ms one-pole so no edge
// clicks; Amt itself glides over 20 ms.
// Clock: while the MPC plays (song position valid), the phase is the song position divided by
// Pulse Div, so the pulse locks to the bar; stopped, it free-runs at the MPC tempo (120 BPM when
// the host gives none) from where it was. A jump of the song position is smoothed by the 2 ms
// glide like any edge.
// Shapes (shape(ph) in 0..1, ph in 0..1 of one Pulse Div):
//   Sine  - raised-cosine-like (smoothstep of a triangle; no per-sample transcendental), full at
//           the start of the step; Width moves the dip (50 % = centre).
//   Gate  - open for Width of the step, closed after it.
//   Pluck - full at the start, falls to 0 over Width of the step (squared: a natural decay).
//   Pump  - 0 at the start, rises to full over Width of the step (sidechain-style ducking).
// Off (Amt 0 and faded out) = idle(): the caller skips it, output bit for bit as before.
#pragma once
#include <cmath>

class Pulse
{
public:
    enum Shape { kSine = 0, kGate, kPluck, kPump };

    void prepare(float sr)
    {
        sr_ = sr;
        smooth_ = 1.0f - std::exp(-1.0f / (0.002f * sr));
        amtStep_ = 1.0f / (0.020f * sr);
    }
    void reset() { amt_ = 0.0f; g_ = 1.0f; ph_ = 0.0; }

    // Once per block. amt 0..1, beats = step length in quarter notes, songPpq valid only when
    // playing (< 0 = free-running), ppqPerSample from the tempo. Returns false while idle.
    // 1.36: force = a mod route drives Pulse (run even at 0: setAmt() moves it per chunk).
    bool begin(float amt, float beats, int shape, float width, double songPpq, double ppqPerSample, bool force = false)
    {
        amtT_ = amt < 0.0f ? 0.0f : (amt > 1.0f ? 1.0f : amt);
        if (!force && amt_ == 0.0f && amtT_ == 0.0f) { g_ = 1.0f; return false; }
        if (beats < 0.01f) beats = 0.01f;
        shape_ = shape < 0 ? 0 : (shape > 3 ? 3 : shape);
        w_ = width < 0.05f ? 0.05f : (width > 0.95f ? 0.95f : width);
        inc_ = ppqPerSample / (double)beats;
        if (songPpq >= 0.0)
        {
            const double p = songPpq / (double)beats;
            ph_ = p - std::floor(p);
        }
        return true;
    }
    void setAmt(float amt) { amtT_ = amt < 0.0f ? 0.0f : (amt > 1.0f ? 1.0f : amt); }   // 1.36, per chunk
    inline float next()
    {
        if (amt_ != amtT_)
            amt_ = amtT_ > amt_ ? std::fmin(amtT_, amt_ + amtStep_) : std::fmax(amtT_, amt_ - amtStep_);
        const float p = (float)ph_;
        float s;
        switch (shape_)
        {
            case kGate: s = p < w_ ? 1.0f : 0.0f; break;
            case kPluck: { const float x = p < w_ ? 1.0f - p / w_ : 0.0f; s = x * x; break; }
            case kPump: { const float x = p < w_ ? p / w_ : 1.0f; s = x; break; }
            default:
            {
                // Triangle with its low point at Width, smoothstepped: 1 at 0 and 1, 0 at Width.
                const float t = p < w_ ? 1.0f - p / w_ : (p - w_) / (1.0f - w_);
                s = t * t * (3.0f - 2.0f * t);
                break;
            }
        }
        const float target = 1.0f - amt_ * (1.0f - s);
        g_ += smooth_ * (target - g_);
        ph_ += inc_;
        if (ph_ >= 1.0) ph_ -= std::floor(ph_);
        return g_;
    }

private:
    float sr_ = 44100.0f, smooth_ = 0.01f, amtStep_ = 0.001f;
    float amt_ = 0.0f, amtT_ = 0.0f, g_ = 1.0f, w_ = 0.5f;
    int shape_ = 0;
    double ph_ = 0.0, inc_ = 0.0;
};
