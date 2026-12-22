// Nebula - EffectsEngine: the bus effects of one engine, in their fixed order.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Signal flow of one block (Nebula::processBlock() calls the two parts in order, after the voices and layers):
//   eq():      Low Cut -> Air
//              (the inline stages run between the two calls: Colour, the looper, Grain, Strings)
//   process(): Step Gate / Duck -> Pulse -> Tape (1x, or 2x oversampled in Quality High) -> Ensemble -> Delay
//              -> Reverb (send modulated) -> Spectral Freeze -> dry / wet -> Mono Bass -> DC blocker, Master,
//              Volume route -> the caller's output hook (FADE OUT, Safety) -> Limiter -> soft clip
// Inputs, all const: FxControls (this block's control values, NebulaTypes.h), ParamSnapshot::Bus (the bus
// parameters as they are after the block's events), Block (the clock, the rhythm grid, the per-tick rings of the
// modulation). The FX parameters change only on the absolute 128-sample grid (fxTick()). Every stage that sits at
// its neutral setting is skipped (no cost, the output bit for bit as without the stage).
//
// process() works in pieces that end on that grid, stage by stage over a piece: no control value changes inside one
// but the ramps, which are read per sample. Every stage keeps its own state and its order in time, so the output is
// that of the chain run sample by sample (as it was up to 1.81), bit for bit.
//
// Shared DSP blocks only (NebulaFx.h, NebulaReverb.h, NebulaMono.h, NebulaPulse.h, NebulaRhythm.h, NebulaSpectral.h,
// framework/dsp); no other engine. No allocation outside prepare(), no virtual call, nothing that blocks.
#pragma once

#include "NebulaTypes.h"
#include "NebulaFx.h"
#include "NebulaReverb.h"
#include "NebulaMono.h"
#include "NebulaPulse.h"
#include "NebulaRhythm.h"
#include "NebulaSpectral.h"
#include "dsp/math.h"
#include "dsp/biquad.h"
#include "dsp/onepole.h"
#include "dsp/smoother.h"
#include "dsp/tempo.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

class EffectsEngine
{
public:
    static constexpr int kChunk = NebulaGrid::kChunk, kFxTick = NebulaGrid::kFxTick, kRing = NebulaGrid::kRing;

    // What one block of process() needs besides the controls and the bus parameters.
    struct Block
    {
        uint64_t clock = 0;                    // absolute sample clock at the block's first sample
        double gridQ0 = 0.0;                   // the rhythm grid's position there (quarter notes)
        double ppqPerSample = 0.0;             // the tempo (0 = none: the grids run at 120 BPM)
        double songPpq = -1.0;                 // the song position there while the MPC plays, else -1
        float stepBeats = 0.25f;               // Step Div (quarter notes)
        const nebula::Rhythm* grid = nullptr;  // the shared step grid (Steps, Swing, Step Chance, Human, levels, seed)
        const FxMod* fxRing = nullptr;         // the evolved / modulated FX values per FX tick (kRing entries)
        const float* pulseRing = nullptr;      // a mod route's Pulse offset per chunk (kRing entries)
        bool pulseRoute = false;               // a mod route to Pulse: pulseRing is read
        bool bare = false;                     // DUO: no output stage (the engines meet before Nebula's own)
    };

    void prepare(double sampleRate) noexcept;
    // A hard reset (an opened instance, a loaded project): every stage silent and at its controls, no glide.
    // m = the FX values of now; master = the master gain; limiter = false leaves the limiter alone (the output
    // stage that DUO's two engines share).
    void hardReset(const FxControls& c, const ParamSnapshot::Bus& p, const FxMod& m, float master, bool limiter) noexcept;

    // Low Cut and Air on the bus.
    void eq(float* L, float* R, int n, const FxControls& c) noexcept;

    // The chain after the inline stages, in place. out(l, r) runs on every sample between the volume and the
    // limiter (FADE OUT, Safety); not with Block::bare.
    template <class OutHook>
    void process(float* L, float* R, int n, const FxControls& c, const ParamSnapshot::Bus& p, const Block& b, OutHook&& out) noexcept;

    // The limiter of DUO's shared output stage (Nebula::duoOut()).
    void limit(float& l, float& r) noexcept { limiter_.process(l, r); }
    // A note-on: Shim Mode Swell starts its swell (ignored otherwise).
    void swellTrigger() noexcept { reverb_.swellTrigger(); }
    // 1.80: each effect's last mode crossfade has finished (a routed Dly / Ens / Rev Mode steps only then).
    bool dlySettled() const noexcept { return delay_.modeSettled(); }
    bool ensSettled() const noexcept { return ens_.modeSettled(); }
    bool revSettled() const noexcept { return reverb_.modeSettled(); }

private:
    // A jump of a value: update() with a move > thr starts (or retargets) a 128-sample linear ramp; a smaller one
    // (or a snap after a reset) jumps there at once. advance(k): k samples on.
    struct JumpRamp
    {
        float cur = 0.0f, tgt = 0.0f, step = 0.0f;
        int left = 0;
        bool update(float t, float thr, bool snap)
        {
            if (snap || std::fabs(t - cur) <= thr) { cur = t; left = 0; }
            else if (left == 0 || t != tgt) { step = (t - cur) * (1.0f / kFxTick); left = kFxTick; }
            tgt = t;
            return left > 0;
        }
        void advance(int k)
        {
            if (k >= left) { left = 0; cur = tgt; }
            else { left -= k; cur += step * (float)k; }
        }
    };
    static constexpr int kEqPiece = 16;        // samples per coefficient update during a ramp

    void busEq(float* L, float* R, int n) noexcept;
    void fxTick(const FxControls& c, int revMode, const FxMod& m) noexcept;
    void setGrid(const nebula::Rhythm& g) noexcept;

    float sr_ = 44100.0f;
    // Bus EQ, tape, reverb mix: the last input of a coefficient computation and its result (pure functions: the
    // same input gives the same bits). prepare() invalidates them.
    bool busCache_ = false;
    float hpHz_ = 0.0f, airDbSet_ = 0.0f, satDrive_ = 0.0f, revMixSet_ = 0.0f, revDry_ = 1.0f, revWet_ = 0.0f;
    mpc::dsp::StereoBiquad hp_, air_;
    mpc::dsp::OnePoleLP satL_, satR_;
    nebula::TapeHi tapeHi_;                    // Quality High: the 2x tape
    float hiCur_ = 0.0f, hiStep_ = 1.0f / 1323.0f;
    // Low Cut (log2 Hz), Air (dB), Tape Drive and Ens Depth (0..1): jumps ramp over 128 samples.
    JumpRamp lcJump_, airJump_, drvJump_, ensJump_;
    // Delay mix, ensemble mix, reverb dry, reverb wet: value used, target, ramp step / samples left.
    float mixCur_[4] = {0.0f, 0.0f, 1.0f, 0.0f}, mixTgt_[4] = {0.0f, 0.0f, 1.0f, 0.0f}, mixStep_[4] = {};
    int mixLeft_[4] = {};
    bool mixSnap_ = true;
    nebula::Rhythm gate_;                      // Step Gate / Duck (its grid settings copied from Block::grid)
    Pulse pulse_;
    nebula::Ensemble ens_;
    float ensDepthCur_ = 0.5f;
    nebula::StereoDelay delay_;
    float lastFbMod_ = 0.0f;
    nebula::ShimmerReverb reverb_;
    float freeze_ = 0.0f, freezeCoef_ = 0.01f;
    float revSend0_ = 1.0f, revSend1_ = 1.0f;  // reverb send gain at the previous / current FX tick
    float volG0_ = 1.0f, volG1_ = 1.0f;        // the Volume destination, likewise
    nebula::SpectralFreeze spec_;
    MonoBass mono_;
    mpc::dsp::DCBlocker dcL_, dcR_;
    mpc::dsp::Smoother master_;
    nebula::Limiter limiter_;
};

inline void EffectsEngine::prepare(double sampleRate) noexcept
{
    sr_ = (float)sampleRate;
    busCache_ = false;   // rate-dependent caches
    ens_.prepare(sampleRate);
    delay_.prepare(sampleRate, 4.05);    // the right line holds Ping-Pong's PP Ratio 2 x 2 s (the same power-of-two buffer as 3.05 s)
    reverb_.prepare(sampleRate, true);   // the longer lines of Rev Mode Vast (allocated here, never in process())
    limiter_.prepare(sampleRate);
    tapeHi_.prepare(sampleRate);
    hiStep_ = 1.0f / (0.03f * sr_);                                  // ~30 ms Normal <-> High crossfade
    spec_.prepare(sr_);   // FFT / overlap-add buffers allocated here (never in process())
    mono_.prepare(sr_);
    pulse_.prepare(sr_);
    gate_.prepare(sr_);
    dcL_.prepare(sampleRate); dcR_.prepare(sampleRate);
    master_.setTime(30.0f, sampleRate);
    freezeCoef_ = mpc::dsp::clamp((float)kFxTick / (0.3f * sr_), 0.0f, 1.0f);  // ~300 ms Freeze crossfade
}

inline void EffectsEngine::hardReset(const FxControls& c, const ParamSnapshot::Bus& p, const FxMod& m, float master, bool limiter) noexcept
{
    revSend0_ = revSend1_ = 1.0f; lastFbMod_ = 0.0f;
    volG0_ = volG1_ = 1.0f;
    mixSnap_ = true;
    hp_.reset(); air_.reset(); satL_.reset(); satR_.reset();
    ens_.reset(); delay_.reset(); reverb_.reset();
    if (limiter) limiter_.reset();
    tapeHi_.reset(); hiCur_ = c.hiT;
    mono_.reset(p.monoBass >= 0.5f, p.monoFreq);   // at its value, no fade
    pulse_.reset();   // fades in from 0 (20 ms), phase from the song position
    gate_.reset();
    spec_.reset();
    dcL_.reset(); dcR_.reset();
    freeze_ = c.freezeT;
    fxTick(c, p.revMode, m);
    ensJump_.update(ensDepthCur_, 0.0f, true);
    master_.snap(master);
    delay_.snapTime(c.dlyTarget);
}

// Low Cut then Air, L and R, side by side sample by sample: every filter does the same Biquad::process() on the
// same inputs in the same order; its state lives in a local copy (registers), so the four recurrences overlap on
// an in-order core instead of running back to back.
inline void EffectsEngine::busEq(float* L, float* R, int n) noexcept
{
    mpc::dsp::Biquad hl = hp_.left(), hr = hp_.right(), al = air_.left(), ar = air_.right();
    for (int i = 0; i < n; ++i)
    {
        const float l = hl.process(L[i]), r = hr.process(R[i]);
        L[i] = al.process(l); R[i] = ar.process(r);
    }
    hp_.left() = hl; hp_.right() = hr; air_.left() = al; air_.right() = ar;
}

// The coefficients are recomputed only when their input changed. A jump of Low Cut (> 0.166 oct, 5 % of its range)
// or Air (> 0.4 dB, 5 % of 0..8 dB) ramps over 128 samples (coefficients per 16-sample piece: Low Cut in octaves,
// Air in dB) instead of stepping at the block boundary; smaller per-block moves (macro glides) step.
inline void EffectsEngine::eq(float* L, float* R, int n, const FxControls& c) noexcept
{
    using mpc::dsp::BiquadCoeffs;
    const bool lcRamp = lcJump_.update(std::log2(c.lowCut), 0.166f, mixSnap_);
    const bool airRamp = airJump_.update(c.airDb, 0.4f, mixSnap_);
    if (!lcRamp && (!busCache_ || !nebula::sameBits(c.lowCut, hpHz_))) { hpHz_ = c.lowCut; hp_.setCoeffs(BiquadCoeffs::highpass(sr_, c.lowCut, 0.7071f)); }
    if (!airRamp && (!busCache_ || !nebula::sameBits(c.airDb, airDbSet_))) { airDbSet_ = c.airDb; air_.setCoeffs(BiquadCoeffs::highShelf(sr_, 5000.0f, 0.7071f, c.airDb)); }
    if (!lcRamp && !airRamp) { if (R != L) busEq(L, R, n); }
    else
    {
        int o = 0;
        while (o < n && (lcJump_.left > 0 || airJump_.left > 0))
        {
            const int m = std::min(kEqPiece, n - o);
            if (lcJump_.left > 0)
            {
                lcJump_.advance(m);   // the last piece lands exactly on the target's coefficients
                hpHz_ = lcJump_.left > 0 ? std::exp2(lcJump_.cur) : c.lowCut;
                hp_.setCoeffs(BiquadCoeffs::highpass(sr_, hpHz_, 0.7071f));
            }
            if (airJump_.left > 0)
            {
                airJump_.advance(m);
                airDbSet_ = airJump_.left > 0 ? airJump_.cur : c.airDb;
                air_.setCoeffs(BiquadCoeffs::highShelf(sr_, 5000.0f, 0.7071f, airDbSet_));
            }
            if (R != L) busEq(L + o, R + o, m);
            o += m;
        }
        if (o < n && R != L) busEq(L + o, R + o, n - o);
    }
}

// FX parameters, on the absolute 128-sample grid.
inline void EffectsEngine::fxTick(const FxControls& c, int revMode, const FxMod& m) noexcept
{
    freeze_ += (c.freezeT - freeze_) * freezeCoef_;
    if (std::fabs(c.freezeT - freeze_) < 1.0e-4f) freeze_ = c.freezeT;
    // Feedback glides only while the matrix modulates it.
    delay_.setExt(c.dlyPP, c.dlySat, c.dlyRatio);   // Dly Mode / Dly Sat / PP Ratio (before set(): Dly Sat darkens the tone)
    delay_.set(c.dlyTarget, c.dlyFb + m.fb, c.dlyTone, m.fb != 0.0f || lastFbMod_ != 0.0f);   // clamped 0..0.95
    lastFbMod_ = m.fb;
    ens_.setVintage(c.ensVintage);     // Ens Mode
    reverb_.setLush(c.revLush, c.shimInt);
    reverb_.setVast(c.revVast);        // Rev Mode Vast (after setLush, before set)
    // Shim Intvl drives the Classic shimmer too when Rev Mode is Classic (Rev Mode Lush in Eco runs Classic at
    // +12); Blend and Reverse / Swell in both modes.
    reverb_.setShimmerExt(revMode == 0 ? c.shimInt : 0, c.shimBlend, c.shimMode);
    reverb_.set(c.revSize, c.revPre, c.revDamp, m.bloom, m.shim, freeze_);
    ensDepthCur_ = m.ens;
    revSend1_ = mpc::dsp::clamp(1.0f + m.rev, 0.0f, 2.5f);
    volG1_ = mpc::dsp::clamp(1.0f + m.vol, 0.0f, 2.0f);
}

inline void EffectsEngine::setGrid(const nebula::Rhythm& g) noexcept
{
    for (int k = 0; k < nebula::Rhythm::kMaxSteps; ++k) gate_.lvl[k] = g.lvl[k];
    gate_.steps = g.steps; gate_.swingO = g.swingO;
    gate_.chance = g.chance; gate_.human = g.human; gate_.seed = g.seed;
}

template <class OutHook>
inline void EffectsEngine::process(float* L, float* R, int n, const FxControls& c, const ParamSnapshot::Bus& p, const Block& b, OutHook&& out) noexcept
{
    using mpc::dsp::clamp;
    using mpc::dsp::fastTanh;
    master_.setTarget(c.master);
    // A Tape Drive jump > 0.05 ramps over 128 samples (gains per sample, tape low-pass cutoffs per 16 samples);
    // smaller moves step per block.
    const bool drvRamp = drvJump_.update(c.drive, 0.05f, mixSnap_);
    const float drv0 = drvRamp ? drvJump_.cur : c.drive;
    if (drvRamp) satDrive_ = -1.0f;   // tape cutoffs are mid-ramp: recompute once it ends
    float satMix = clamp(drv0 * 3.0f, 0.0f, 1.0f);
    float pre = 1.0f + 5.0f * drv0, bias = 0.15f * drv0;
    float comp = 1.0f / (1.0f + 4.0f * drv0), biasOut = fastTanh(bias);
    if (!drvRamp && (!busCache_ || !nebula::sameBits(c.drive, satDrive_)))
    {
        satDrive_ = c.drive;
        satL_.setCutoff(20000.0f - 12000.0f * c.drive, sr_); satR_.setCutoff(20000.0f - 12000.0f * c.drive, sr_);
    }
    if (!busCache_ || !nebula::sameBits(c.revMix, revMixSet_))
    {
        revMixSet_ = c.revMix;
        revDry_ = std::cos(c.revMix * mpc::dsp::kHalfPi); revWet_ = std::sin(c.revMix * mpc::dsp::kHalfPi);
    }
    busCache_ = true;
    // The delay / ensemble mix and the reverb dry / wet gains ramp over 128 samples at every change (a slow Rev Mix
    // turn or a Space / Dream macro glide would step them at each block boundary: zipper); values that do not change
    // are untouched. While the mood macros settle after a reset / program change (c.mixLegacy) a move <= 0.05
    // applies at once and a larger one ramps.
    const float mixT[4] = {c.dlyMix, c.ensMix, revDry_, revWet_};
    for (int k = 0; k < 4; ++k)
    {
        const bool snap = mixSnap_ || (c.mixLegacy ? std::fabs(mixT[k] - mixCur_[k]) <= 0.05f
                                                   : mixLeft_[k] == 0 && mixT[k] == mixCur_[k]);
        if (snap) { mixCur_[k] = mixT[k]; mixLeft_[k] = 0; }
        else if (mixLeft_[k] == 0 || mixT[k] != mixTgt_[k])
        {
            mixStep_[k] = (mixT[k] - mixCur_[k]) * (1.0f / kFxTick); mixLeft_[k] = kFxTick;
        }
        mixTgt_[k] = mixT[k];
    }
    mixSnap_ = false;
    // Quality High: oversampled tape, crossfaded with the 1x stage (Normal / Eco skip it).
    const bool hiRun = c.hiT > 0.0f || hiCur_ > 0.0f;
    if (hiRun) tapeHi_.setCutoff(20000.0f - 12000.0f * drv0);
    // Mono Bass: skipped entirely while Off and faded out.
    const bool monoRun = mono_.begin(p.monoBass >= 0.5f, p.monoFreq, n);
    // Step Gate / Duck, on the bus before Pulse and the tape: skipped entirely while both are 0 and faded out.
    {
        const double qps = b.ppqPerSample > 0.0 ? b.ppqPerSample : 2.0 / (double)sr_;
        static const float kDuckBeats[4] = {2.0f, 1.0f, 0.5f, 0.25f};
        setGrid(*b.grid);
        if (gate_.begin(b.gridQ0, qps, b.stepBeats, p.stepGate * 0.01f, p.stepShape == 1,
                        p.duck * 0.01f, kDuckBeats[clamp(p.duckDiv, 0, 3)], p.duckShape))
        {
            if (R != L) for (int i = 0; i < n; ++i) { const float g = gate_.next(); L[i] *= g; R[i] *= g; }
            else for (int i = 0; i < n; ++i) L[i] *= gate_.next();
        }
    }
    // Pulse: skipped entirely while Pulse is 0 and faded out.
    float pulseBeats = mpc::dsp::divisionBeats(p.pulseDiv);
    {   // Pulse Poly: N pulses in the time of M divisions (1:1 leaves the value as it was)
        const int pp = clamp(p.pulsePoly, 0, PolyRatios::kCount - 1);
        if (pp != 0) pulseBeats = pulseBeats * PolyRatios::kM[pp] / PolyRatios::kN[pp];
    }
    // A mod route to Pulse adds to the amount per 32-sample chunk (Block::pulseRing, written at the chunk's control
    // tick); no route: the knob value.
    const float pulseBase = p.pulse * 0.01f;
    const float* const pulseRing = b.pulseRing;
    auto pulseAt = [&](uint64_t ck) { return clamp(pulseBase + pulseRing[(ck / (uint64_t)kChunk) & (uint64_t)(kRing - 1)], 0.0f, 1.0f); };
    const bool pulseExt = b.pulseRoute;
    const uint64_t clock = b.clock;
    const float pulseAmt = pulseExt ? pulseAt(clock) : pulseBase;
    const bool pulseRun = pulse_.begin(pulseAmt, pulseBeats,
                                       p.pulseShape, p.pulseWidth * 0.01f,
                                       b.songPpq,
                                       b.ppqPerSample > 0.0 ? b.ppqPerSample : 2.0 / (double)sr_, pulseExt);

    // High with constant tape settings (no Drive ramp in this block) runs the oversampled tape a piece at a time
    // (TapeHi::processBlock: its FIR sums vectorised across time, bit-identical to process() per sample).
    static_assert(kFxTick <= nebula::TapeHi::kMaxBlock && kFxTick <= nebula::kRunMax, "a piece fits the block stages");
    const bool hiBlock = hiRun && !drvRamp;
    for (int at = 0; at < n; )
    {
        const uint64_t ck0 = clock + (uint64_t)at;
        const int tick0 = (int)(ck0 % kFxTick), m = std::min(n - at, kFxTick - tick0);
        if (tick0 == 0)
        {
            // FX parameters (incl. evolved ones) change only on the absolute 128-sample grid.
            revSend0_ = revSend1_; volG0_ = volG1_;
            fxTick(c, p.revMode, b.fxRing[(ck0 / kFxTick) & (kRing - 1)]);   // sets revSend1_
            // An Ens Depth jump > 0.05 (knob, program change) glides over the next 128 samples (the ensemble delay
            // times stepped); evolution moves stay per tick.
            ensJump_.update(ensDepthCur_, 0.05f, false);
            // Spectral Freeze latched on the same grid; the tail of Rev Mode Vast decays in its own (longer) time.
            spec_.tick(c.specOn, c.eco, c.revVast ? nebula::ShimmerReverb::vastDecay(c.revSize) : 1.2f + 28.0f * c.revSize * c.revSize);
        }

        // Pulse -> tape.
        float l[kFxTick], r[kFxTick];
        for (int k = 0; k < m; ++k) { l[k] = L[at + k]; r[k] = R[at + k]; }
        if (pulseRun)
            for (int k = 0; k < m; ++k)
            {
                const uint64_t ck = ck0 + (uint64_t)k;
                if (pulseExt && (ck % (uint64_t)kChunk) == 0) pulse_.setAmt(pulseAt(ck));   // the route
                const float pg = pulse_.next(); l[k] *= pg; r[k] *= pg;
            }
        float hl[kFxTick], hr[kFxTick];
        if (hiBlock)
        {
            for (int k = 0; k < m; ++k) { hl[k] = l[k]; hr[k] = r[k]; }
            tapeHi_.processBlock(hl, hr, m, pre, bias, biasOut, comp, satMix);
        }
        if (hiRun || drvRamp || satMix > 0.0f)
            for (int k = 0; k < m; ++k)
            {
                if (drvRamp && drvJump_.left > 0)
                {
                    drvJump_.advance(1);   // the last step uses the drive itself: same values as the block path
                    const float d = drvJump_.left > 0 ? drvJump_.cur : c.drive;
                    satMix = clamp(d * 3.0f, 0.0f, 1.0f);
                    pre = 1.0f + 5.0f * d; bias = 0.15f * d;
                    comp = 1.0f / (1.0f + 4.0f * d); biasOut = fastTanh(bias);
                    if ((drvJump_.left & (kEqPiece - 1)) == 0)
                    {
                        satL_.setCutoff(20000.0f - 12000.0f * d, sr_); satR_.setCutoff(20000.0f - 12000.0f * d, sr_);
                        if (hiRun) tapeHi_.setCutoff(20000.0f - 12000.0f * d);
                        if (drvJump_.left == 0) satDrive_ = c.drive;
                    }
                }
                float xl = l[k], xr = r[k];
                if (hiRun && !hiBlock) { hl[k] = xl; hr[k] = xr; tapeHi_.process(hl[k], hr[k], pre, bias, biasOut, comp, satMix); }
                if (!hiRun || hiCur_ < 1.0f)
                {
                    // Tape saturation (asymmetric tanh + gentle top roll-off).
                    if (satMix > 0.0f)
                    {
                        const float sl = satL_.process((fastTanh(pre * xl + bias) - biasOut) * comp);
                        const float sr = satR_.process((fastTanh(pre * xr + bias) - biasOut) * comp);
                        xl += satMix * (sl - xl); xr += satMix * (sr - xr);
                    }
                    if (hiRun) { xl += hiCur_ * (hl[k] - xl); xr += hiCur_ * (hr[k] - xr); }
                }
                else { xl = hl[k]; xr = hr[k]; }
                if (hiRun)
                {
                    if (hiCur_ < c.hiT) hiCur_ = std::min(c.hiT, hiCur_ + hiStep_);
                    else if (hiCur_ > c.hiT) hiCur_ = std::max(c.hiT, hiCur_ - hiStep_);
                }
                l[k] = xl; r[k] = xr;
            }

        // The mix gains and the ensemble depth of each sample.
        float mix[4][kFxTick], depth[kFxTick];
        for (int j = 0; j < 4; ++j)
        {
            int k = 0;
            for (; k < m && mixLeft_[j] > 0; ++k)
            {
                mixCur_[j] = --mixLeft_[j] == 0 ? mixTgt_[j] : mixCur_[j] + mixStep_[j];
                mix[j][k] = mixCur_[j];
            }
            const float v = mixCur_[j];
            for (; k < m; ++k) mix[j][k] = v;
        }
        for (int k = 0; k < m; ++k)
        {
            if (ensJump_.left > 0) ensJump_.advance(1);
            depth[k] = ensJump_.cur;
        }

        // Ensemble -> Delay -> Reverb -> Spectral Freeze -> dry / wet -> Mono Bass.
        ens_.run(l, r, mix[1], depth, m);
        for (int k = 0; k < m; ++k) delay_.process(l[k], r[k], mix[0][k]);
        float wl[kFxTick], wr[kFxTick];
        // Reverb send modulation (mod matrix, Gravity, Flyby): gain into the reverb, ramped sample by sample between
        // FX ticks; the reverb itself smooths it into a swell.
        if (revSend0_ != 1.0f || revSend1_ != 1.0f)
        {
            float sl[kFxTick], sr[kFxTick];
            NEBULA_VEC for (int k = 0; k < m; ++k)
            {
                const float t = (float)(tick0 + k + 1) * (1.0f / kFxTick);
                const float sg = revSend0_ + (revSend1_ - revSend0_) * t;
                sl[k] = l[k] * sg; sr[k] = r[k] * sg;
            }
            reverb_.run(sl, sr, wl, wr, m);
        }
        else reverb_.run(l, r, wl, wr, m);
        for (int k = 0; k < m && spec_.needsRun(); ++k) spec_.process(wl[k], wr[k]);   // Spectral Freeze (idle: skipped)
        NEBULA_VEC for (int k = 0; k < m; ++k)
        {
            l[k] = l[k] * mix[2][k] + wl[k] * mix[3][k];
            r[k] = r[k] * mix[2][k] + wr[k] * mix[3][k];
        }
        if (monoRun) for (int k = 0; k < m; ++k) mono_.process(l[k], r[k]);   // the lows of the master in mono

        // Output safety: DC blocker, master gain; the Volume routes (DUO: the SOLO's, before the BED joins).
        for (int k = 0; k < m; ++k)
        {
            const float g = master_.process();
            l[k] = mpc::dsp::sanitize(dcL_.process(l[k])) * g;
            r[k] = mpc::dsp::sanitize(dcR_.process(r[k])) * g;
        }
        if (volG0_ != 1.0f || volG1_ != 1.0f)
            NEBULA_VEC for (int k = 0; k < m; ++k)
            {
                const float vg = volG0_ + (volG1_ - volG0_) * ((float)(tick0 + k + 1) * (1.0f / kFxTick));
                l[k] *= vg; r[k] *= vg;
            }
        if (b.bare)   // DUO: the two engines meet before the one output stage
            NEBULA_VEC for (int k = 0; k < m; ++k) { L[at + k] = l[k]; R[at + k] = r[k]; }
        else
            for (int k = 0; k < m; ++k)
            {
                out(l[k], r[k]);
                limiter_.process(l[k], r[k]);
                L[at + k] = mpc::dsp::softClip(l[k]);
                if (R != L) R[at + k] = mpc::dsp::softClip(r[k]);
            }
        at += m;
    }
    if (hiRun && hiCur_ == 0.0f && c.hiT == 0.0f) tapeHi_.reset();   // left High: start clean next time
}
