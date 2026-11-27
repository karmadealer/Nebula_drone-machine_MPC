// Nebula 1.35 - amp envelope with Decay / Sustain and adjustable curves.
//
// SPDX-License-Identifier: MIT
//
// The framework's mpc::dsp::ADSR (framework/dsp/adsr.h, MIT) with two curve controls added.
// At Atk Curve 0 and Rel Curve 0 every coefficient is computed from the same expressions and
// constants as ADSR, and process() runs the same arithmetic, so the output is bit-identical
// to the 1.34 envelope (tests/envtest.cpp, regressq).
//
// Curves (they change the shape, never the time: the attack still reaches 1 after Attack ms):
//   Atk Curve -100..0 %: punchier (the one-pole charges towards 1 + r, r 0.003 .. 0.3);
//             0 = Nebula's attack up to 1.34 (r 0.3, a fast-start exponential);
//             0..+50 %: r 0.3 .. 30, towards a straight line;
//             +50..+100 %: a linear ramp bent into a slow start ("swell", t^2 at +100 %).
//   Rel Curve -100..0 %: decay / release fall faster at first (undershoot r 1e-6 .. 1e-4);
//             0 = 1.34 (r 1e-4); 0..+100 %: r 1e-4 .. 10, towards a straight fade that holds
//             the level longer.
// Sustain moved while a note holds: the level glides to it at the Decay rate (no jump).
// Sustain 0: the voice ends (Idle) when the decay reaches silence, like a one-shot, so a held
// or plucked note with no sustain frees its voice instead of rendering silence.
// No allocation; set() costs a few exp / log and is cached by the caller (Nebula::setEnv).
#pragma once

#include <cmath>

class AmpEnv
{
public:
    enum class Stage { Idle = 0, Attack, Decay, Sustain, Release };

    void setSampleRate(double sr) { sr_ = (float)sr; set(attackMs_, decayMs_, sustain_, releaseMs_, aCurve_, rCurve_); }

    void set(float attackMs, float decayMs, float sustain, float releaseMs, float aCurve = 0.0f, float rCurve = 0.0f)
    {
        attackMs_ = attackMs; decayMs_ = decayMs; sustain_ = sustain < 0.0f ? 0.0f : (sustain > 1.0f ? 1.0f : sustain); releaseMs_ = releaseMs;
        if (aCurve != aCurve_ || !kReady_) setAttackCurve(aCurve);
        if (rCurve != rCurve_ || !kReady_) setReleaseCurve(rCurve);
        kReady_ = true;
        if (linAtk_)
        {
            const float samples = attackMs * 0.001f * sr_;
            attInc_ = samples < 1.0f ? 1.0f : 1.0f / samples;
        }
        else
        {
            attackCoef_ = coef(attackMs, attackK_);
            attackBase_ = (1.0f + attackR_) * (1.0f - attackCoef_);
        }
        decayCoef_   = coef(decayMs,   relK_);
        decayBase_   = (sustain_ - relR_) * (1.0f - decayCoef_);
        riseBase_    = (sustain_ + relR_) * (1.0f - decayCoef_);
        // Sustain moved while the note holds: glide there at the Decay rate (down like the decay,
        // up as its mirror image) instead of jumping (Sustain is the one stage that does not move).
        if ((stage_ == Stage::Sustain || stage_ == Stage::Decay) && level_ != sustain_)
        {
            stage_ = Stage::Decay;
            rising_ = level_ < sustain_;
        }
        releaseCoef_ = coef(releaseMs, relK_);
        releaseBase_ = -relR_ * (1.0f - releaseCoef_);
    }

    void noteOn() { stage_ = Stage::Attack; a0_ = level_; t_ = 0.0f; rising_ = false; }   // keeps current level
    void noteOff() { if (stage_ != Stage::Idle) stage_ = Stage::Release; }
    void reset() { stage_ = Stage::Idle; level_ = 0.0f; }

    bool isActive() const { return stage_ != Stage::Idle; }
    bool isReleasing() const { return stage_ == Stage::Release; }
    Stage stage() const { return stage_; }
    float level() const { return level_; }

    float process()
    {
        switch (stage_)
        {
            case Stage::Idle: break;
            case Stage::Attack:
                if (linAtk_)
                {
                    t_ += attInc_;
                    if (t_ >= 1.0f) { level_ = 1.0f; stage_ = Stage::Decay; }
                    else level_ = a0_ + (1.0f - a0_) * (t_ * (bend0_ + bend_ * t_));
                }
                else
                {
                    level_ = attackBase_ + level_ * attackCoef_;
                    if (level_ >= 1.0f) { level_ = 1.0f; stage_ = Stage::Decay; }
                }
                break;
            case Stage::Decay:
                if (rising_)   // 1.35: towards a Sustain raised while the note holds
                {
                    level_ = riseBase_ + level_ * decayCoef_;
                    if (level_ >= sustain_) { level_ = sustain_; stage_ = Stage::Sustain; rising_ = false; }
                    break;
                }
                level_ = decayBase_ + level_ * decayCoef_;
                if (level_ <= sustain_)
                {
                    level_ = sustain_;
                    stage_ = Stage::Sustain;
                    if (sustain_ < kSilence) { level_ = 0.0f; stage_ = Stage::Idle; }   // 1.35: one-shot
                }
                break;
            case Stage::Sustain:
                level_ = sustain_;
                break;
            case Stage::Release:
                level_ = releaseBase_ + level_ * releaseCoef_;
                if (level_ <= kSilence) { level_ = 0.0f; stage_ = Stage::Idle; }
                break;
        }
        return level_;
    }

private:
    // ADSR's constants (dsp/adsr.h): the default curves use exactly these.
    static constexpr float kAttackRatio = 0.3f;
    static constexpr float kDecayRatio  = 0.0001f;
    static constexpr float kSilence     = 0.0005f;

    void setAttackCurve(float c)
    {
        aCurve_ = c;
        c = c < -1.0f ? -1.0f : (c > 1.0f ? 1.0f : c);
        linAtk_ = c > 0.5f;
        if (c == 0.0f) { attackR_ = kAttackRatio; attackK_ = std::log((1.0f + kAttackRatio) / kAttackRatio); }
        else if (!linAtk_)
        {
            // r = 0.3 x 100^c below 0 (0.003 at -100 %), 0.3 x 100^(2c) above (30 at +50 %).
            attackR_ = kAttackRatio * std::exp2((c < 0.0f ? 6.643856f : 13.287712f) * c);
            attackK_ = std::log((1.0f + attackR_) / attackR_);
        }
        else
        {
            // s(t) = t ((1 - k) + k t), k 0 .. 1 from +50 to +100 %: linear -> t^2.
            const float k = 2.0f * c - 1.0f;
            bend0_ = 1.0f - k; bend_ = k;
            if (stage_ == Stage::Attack) { a0_ = level_; t_ = 0.0f; }   // switched while rising
        }
    }

    void setReleaseCurve(float c)
    {
        rCurve_ = c;
        c = c < -1.0f ? -1.0f : (c > 1.0f ? 1.0f : c);
        if (c == 0.0f) { relR_ = kDecayRatio; relK_ = std::log((1.0f + kDecayRatio) / kDecayRatio); }
        else
        {
            // r = 1e-4 x 10^(2c) below 0 (1e-6 at -100 %), 1e-4 x 10^(5c) above (10 at +100 %).
            relR_ = kDecayRatio * std::exp2((c < 0.0f ? 6.643856f : 16.609640f) * c);
            relK_ = std::log((1.0f + relR_) / relR_);
        }
    }

    float coef(float ms, float k) const
    {
        const float samples = ms * 0.001f * sr_;
        if (samples < 1.0f) return 0.0f;
        return std::exp(-k / samples);
    }

    float sr_ = 44100.0f;
    float attackMs_ = 5.0f, decayMs_ = 100.0f, sustain_ = 0.8f, releaseMs_ = 100.0f;
    float aCurve_ = 0.0f, rCurve_ = 0.0f;
    bool kReady_ = false, linAtk_ = false, rising_ = false;
    float attackR_ = kAttackRatio, attackK_ = 0.0f, relR_ = kDecayRatio, relK_ = 0.0f;
    float attackCoef_ = 0.0f, attackBase_ = 1.3f, decayCoef_ = 0.0f, decayBase_ = 0.8f, riseBase_ = 0.8f, releaseCoef_ = 0.0f, releaseBase_ = 0.0f;
    float attInc_ = 0.0f, bend0_ = 1.0f, bend_ = 0.0f, a0_ = 0.0f, t_ = 0.0f;
    Stage stage_ = Stage::Idle;
    float level_ = 0.0f;
};
