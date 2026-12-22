// VoiceSynth: the sound of the voices, a support class of the VoiceEngine (which owns it).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
//   start / release   the synthesis start of a note on the voice the engine chose (oscillator phases, filter and
//                     comb states, chord tones, Swell In, envelopes, Texture heads) and its release
//   tick              once per control tick, after the modulation: the glides of the oscillator controls (unison
//                     gains, wave positions, pitches, sub, noise, subharmonics, cutoff, chord level), Strum / Arp,
//                     Cross FM, chord-tone detune and spread, the filter LFO and the shared cutoff, the voice filter's
//                     tick, wow / flutter, the noise tone, then every sounding voice (DUO's glide, the filter
//                     envelope, tuning and Diatonic glides, chord-tone crossfades, pitch and filter), the noise and
//                     dust levels, the Texture's mix ramp and voice pitches
//   renderVoices      one chunk of every sounding voice into the output: sub phases, unison oscillators, chord
//                     tones, subharmonics, Cross FM, the sub, Texture, the voice filter and the envelope
//   renderNoise       the noise layer and the Memory dust (hiss + crackle)
//
// The functions are templates on the voice container (the VoiceEngine: voices, filter, Strum, progression, bend)
// and on a port P to the rest of Nebula, called where the old code read or did it:
//
//   float bhCents()               the Black Hole redshift (cents)
//   void bedGlide(Voice&)         DUO's BED: a voice gliding to its next note
//   float texKeyHz(const Voice&)  a voice's Texture pitch
//   void assignTones(Voice&, b)   the chord tones of a voice (b: they start at their targets)
//   float swellMs()               Swell In of a new note (0 = the note's own attack)
//   VoiceClock clock()            the step clock (Strum / Arp)
//   float human()                 Rhythm Human (the Arp)
//   float wowValue(...)           wow + flutter from the evolution's phases
//   const TextureBank& bank()     the Texture files
#pragma once

#include "NebulaTypes.h"
#include "NebulaFx.h"        // MorphOsc, sin01, par01, sameBits
#include "NebulaEnv.h"       // AmpEnv
#include "NebulaSimd.h"
#include "NebulaTexture.h"   // TexturePlayer
#include "NebulaVoiceLP.h"
#include "NebulaVoiceFilter.h"
#include "dsp/math.h"
#include "dsp/noise.h"
#include "dsp/svf.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

class VoiceSynth
{
public:
    static constexpr int kChunk = NebulaGrid::kChunk;
    static constexpr int kMaxVoices = 8;                 // = VoiceEngine::kMaxVoices
    static constexpr int kMaxUni = VoiceControls::kMaxUni;
    static constexpr int kSlots = 6;                     // = VoiceEngine::kSlots

    // The rate-dependent parts: the noise filters, the tuning glide, the noise tone set again.
    void prepare(double sampleRate)
    {
        sr_ = (float)sampleRate;
        noiseToneSet_ = -1.0f;
        noiseFL_.setSampleRate(sampleRate); noiseFR_.setSampleRate(sampleRate);
        tuneCoef_ = 1.0f - std::exp(-(float)kChunk / (0.3f * sr_));     // ~0.3 s tuning glide
    }
    // The noise and dust layers from their start.
    void resetNoise()
    {
        noiseFL_.reset(); noiseFR_.reset();
        dustRng_.reseed(0x2545F491u); dustLpL_ = dustLpR_ = crL_ = crR_ = 0.0f;
    }
    // The oscillator controls at their targets (no glide).
    void snap(const VoiceControls& vc)
    {
        for (int k = 0; k < kMaxUni; ++k) { g1L_[k] = vc.g1LT[k]; g1R_[k] = vc.g1RT[k]; g2L_[k] = vc.g2LT[k]; g2R_[k] = vc.g2RT[k]; }
        pos1_ = vc.pos1T; pos2_ = vc.pos2T; cents1_ = vc.cents1T; cents2_ = vc.cents2T; chordLvl_ = vc.chordLvlT;
        sub_ = vc.subT; noise_ = vc.noiseT; cutLog_ = vc.cutLogT;
    }

    nebula::TexturePlayer& tex() { return tex_; }
    const nebula::TexturePlayer& tex() const { return tex_; }
    float wow() const { return wowCents_; }     // wow + flutter of this tick (cents)
    float drone() const { return drone_; }      // the sounding voices' level of this tick, 0..1
    float chordLvl() const { return chordLvl_; }   // the chord tones' level now (a new tone starts at it)

    // The voices' resonance now (the knob + the mod routes).
    static float reso(const VoiceControls& vc, const ModFrame& mf) { return mpc::dsp::clamp(vc.reso + mf.reso, 0.0f, 0.9f); }

    // The amp envelope's settings; AmpEnv::set() (3 exp per call) only when its arguments change (set() is a pure
    // function of them, so skipping a repeat is exact). Swell In stretches the attack.
    template <class V>
    static void setEnv(V& v, float rel, const VoiceControls& vc)
    {
        using nebula::sameBits;
        const float atk = v.swellMs > vc.ampAtk ? v.swellMs : vc.ampAtk;   // 1.60 Swell In stretches the attack
        if (sameBits(atk, v.envAtk) && sameBits(rel, v.envRel) && sameBits(vc.ampDec, v.envDec)
            && sameBits(vc.ampSus, v.envSus) && sameBits(vc.atkCurve, v.envAc) && sameBits(vc.relCurve, v.envRc)) return;
        v.envAtk = atk; v.envRel = rel; v.envDec = vc.ampDec; v.envSus = vc.ampSus; v.envAc = vc.atkCurve; v.envRc = vc.relCurve;
        v.env.set(atk, vc.ampDec, vc.ampSus, rel, vc.atkCurve, vc.relCurve);
    }

    template <class E, class P, class V>
    void start(E& vox, P& p, V& v, bool wasSounding, const VoiceControls& vc, const ModFrame& mf)
    {
        using namespace mpc::dsp; using namespace nebula;
        const int n = v.note;
        if (!wasSounding)
        {
            v.rng.reseed(0x9E3779B9u ^ (uint32_t)(n * 7919 + v.order * 104729));
            for (int k = 0; k < kMaxUni; ++k) { v.o1[k].setPhase(v.rng.nextFloat()); v.o2[k].setPhase(v.rng.nextFloat()); }
            v.subPh = 0.0f;
            v.fl.reset(); v.fr.reset();
            for (int j = 0; j < 2; ++j) { v.drift[j] = v.driftT[j] = 0.0f; v.driftCnt[j] = 0; }
            for (auto& s : v.slots) { s.g = s.gT = s.a0 = s.a1 = 0.0f; }
            for (int k = 0; k < kSlots; ++k) v.strumEnv[k] = v.strumLvl[k] = 0.0f;
            // Filter 2 and comb state of the new note (the comb line only while the comb runs).
            v.f2l.reset(); v.f2r.reset(); v.combLp[0] = v.combLp[1] = 0.0f; v.combW = 0;
            v.fw.reset(); v.fwr.reset(); v.fenv = v.fenvBite = 0.0f; v.cutSet = -1.0f;   // LP24 Warm, filter envelope
            v.sh1.setPhase(0.0f); v.sh2.setPhase(0.0f);   // subharmonics start with the note
            // No Cross FM signal from the voice's previous note.
            for (int i = 0; i < kChunk; ++i) v.xfmCur[i] = v.xfmPrev[i] = 0.0f;
            v.xfmLp = 0.0f; for (auto& u : v.xfmLpU) u = 0.0f;
            vox.filter().clearComb(vox.index(v));   // only while the comb runs
            p.assignTones(v, true);    // chord tones start with the note (the amp envelope fades them in)
        }
        else p.assignTones(v, false);
        v.swellMs = p.swellMs();   // Swell In (0 = the note's own attack)
        // Every note-on starts the filter envelope's attack (from where it is: a retriggered voice rises from its
        // current value) and the VLFO Delay fade.
        v.fenvStage = 0; v.age = 0;
        setEnv(v, vc.ampRel, vc);
        v.env.noteOn();
        voiceControl(vox, p, v, vc, mf, nullptr);
        // Texture: new grains for a new note (own random generator: v.rng is untouched), pitch now.
        if (!wasSounding) v.tx.start(n, v.order);
        if (tex_.wants()) tex_.setVoice(v.tx, p.texKeyHz(v));
    }

    template <class V>
    void release(V& v, bool fade, const VoiceControls& vc)
    {
        v.gate = false; v.held = false; v.fadeRel = fade;
        setEnv(v, fade ? vc.holdFade : vc.ampRel, vc);
        // The filter envelope falls to 0 with the amp release (time constant release / 3).
        v.fenvStage = 2;
        v.fenvRelCoef = std::exp(-3.0f * (float)kChunk / (std::max(10.0f, fade ? vc.holdFade : vc.ampRel) * 0.001f * sr_));
        v.env.noteOff();
    }

    // Per-voice control: pitch (drift, wow, bend), oscillator increments, filter. lp = the shared low-pass of this
    // control tick (nullptr: computed here).
    template <class E, class P, class V>
    void voiceControl(E& vox, P& p, V& v, const VoiceControls& vc, const ModFrame& mf, const VoiceLPCoeffs* lp)
    {
        using namespace mpc::dsp; using namespace nebula;
        for (int j = 0; j < 2; ++j)
        {
            if (--v.driftCnt[j] <= 0)
            {
                v.driftT[j] = v.rng.nextBipolar();
                v.driftCnt[j] = (int)((1.0f + 3.0f * v.rng.nextFloat()) * sr_ / kChunk);   // new target every 1-4 s
            }
            v.drift[j] += vc.driftCoef * (v.driftT[j] - v.drift[j]);
        }
        float common = wowCents_ + vox.bend() + v.tune + mf.cents;
        if (vox.prog().cents() != 0.0f) common += vox.prog().cents();   // 1.39 chord progression
        if (p.bhCents() != 0.0f) common += p.bhCents();       // 1.53 Black Hole redshift
        if (v.dia != 0.0f) common += v.dia;             // 1.42 Diatonic: this note's own move
        if (v.gl != 0.0f) common += v.gl;               // 1.74 BED: gliding to its next note
        // 1.37 Vox LFO -> Pitch: each voice at its own phase (note x golden ratio), +-200 ct per unit.
        if (mf.vlfoPitch != 0.0f)
        {
            float vib = clamp(200.0f * mf.vlfoPitch * mf.vlfo(mf.vlfoPh + 0.618034 * (double)(v.role >= 0 ? v.vibNote : v.note < 0 ? 0 : v.note)), -1200.0f, 1200.0f);
            // 1.65 VLFO Delay: the vibrato fades in (smoothstep) over the delay after this voice's note-on.
            if ((float)v.age < vc.vlfoDelayTicks) { const float r = (float)v.age / vc.vlfoDelayTicks; vib *= r * r * (3.0f - 2.0f * r); }
            common += vib;
        }
        const float f1 = v.baseHz * std::exp2(((v.role >= 0 ? cents1_ + v.oc1 : cents1_) + common + v.drift[0] * vc.drift * 18.0f) / 1200.0f);
        const float f2 = v.baseHz * std::exp2(((v.role >= 0 ? cents2_ + v.oc2 : cents2_) + common + v.drift[1] * vc.drift * 18.0f) / 1200.0f);
        const float inv = 1.0f / sr_;
        for (int k = 0; k < nUni_; ++k)
        {
            v.o1[k].setInc(f1 * vc.uniR1[k] * inv);
            v.o2[k].setInc(f2 * vc.uniR2[k] * inv);
        }
        v.subInc = clamp(f1 * 0.5f * inv, 0.0f, 0.45f);
        if (subh1_ > 0.0f || vc.subh1T > 0.0f) v.sh1.setInc(f1 * inv / (float)vc.subh1Div);   // 1.33
        if (subh2_ > 0.0f || vc.subh2T > 0.0f) v.sh2.setInc(f2 * inv / (float)vc.subh2Div);
        for (auto& s : v.slots)
        {
            if (s.g <= 0.0f && s.gT <= 0.0f) continue;
            // exp2 only when the pitch offset moved (it is constant once a tone has glided in).
            const float sc = s.dia != 0.0f ? s.c + s.dia : s.c;   // 1.42 Diatonic: + the tone's own move
            if (!sameBits(sc, s.expC)) { s.expC = sc; s.expV = std::exp2(sc / 1200.0f); }
            const float fs = f1 * s.expV * inv;
            s.oL.setInc(fs * chordDet_);
            s.oR.setInc(fs / chordDet_);
        }
        if (vc.fenvOn) VoiceFilter::voiceCut(v, vc, cutLogNow_, reso(vc, mf));                     // 1.65: this voice's own cutoff (envelope, velocity, key)
        else if (lp) { v.fl.set(*lp); v.fr.set(*lp); v.cutSet = -1.0f; }   // control tick: computed once for all voices
        else
        {
            const VoiceLPCoeffs c = v.fl.coeffs(cutHz_, reso(vc, mf));
            v.fl.set(c); v.fr.set(c); v.cutSet = -1.0f;
        }
    }

    template <class E, class P>
    void tick(E& vox, P& p, const VoiceControls& vc, const ModFrame& mf, float ctrlCoef, float fadeStep)
    {
        using namespace mpc::dsp; using namespace nebula;
        const float c = ctrlCoef;
        int nu = 0;
        for (int k = 0; k < kMaxUni; ++k)
        {
            g1L_[k] += c * (vc.g1LT[k] - g1L_[k]); g1R_[k] += c * (vc.g1RT[k] - g1R_[k]);
            g2L_[k] += c * (vc.g2LT[k] - g2L_[k]); g2R_[k] += c * (vc.g2RT[k] - g2R_[k]);
            if (g1L_[k] + g1R_[k] + g2L_[k] + g2R_[k] > 1.0e-4f) nu = k + 1;
        }
        nUni_ = nu > vc.unison ? nu : vc.unison;
        pos1_ += c * (vc.pos1T - pos1_); pos2_ += c * (vc.pos2T - pos2_);
        cents1_ += c * (vc.cents1T - cents1_); cents2_ += c * (vc.cents2T - cents2_);
        sub_ += c * (vc.subT - sub_); noise_ += c * (vc.noiseT - noise_);
        // 1.33 subharmonic levels: glide, exactly 0 once faded out (then nothing renders).
        if (subh1_ != vc.subh1T) { subh1_ += c * (vc.subh1T - subh1_); if (std::fabs(vc.subh1T - subh1_) < 1.0e-5f) subh1_ = vc.subh1T; }
        if (subh2_ != vc.subh2T) { subh2_ += c * (vc.subh2T - subh2_); if (std::fabs(vc.subh2T - subh2_) < 1.0e-5f) subh2_ = vc.subh2T; }
        cutLog_ += c * (vc.cutLogT - cutLog_);
        chordLvl_ += c * (vc.chordLvlT - chordLvl_);
        vox.strum().tick(vox, vc, p.clock(), p.human(), mf.evo.varSeed, sr_);   // Strum / Arp
        xfmTick(vox, vc, ctrlCoef);     // 1.34
        const float strumAmt = vox.strum().amt();
        const bool strumOn = strumAmt > 0.0f;
        {
            const float x = vc.det * mf.detMul * 0.3f / 1200.0f;
            if (!sameBits(x, chordDetX_)) { chordDetX_ = x; chordDet_ = std::exp2(x); }   // exp2(0) = 1 = initial
        }
        const float w = clamp(vc.spr, 0.0f, 1.0f);
        slotNear_ = std::sqrt(0.5f + 0.5f * w); slotFar_ = std::sqrt(0.5f - 0.5f * w);

        // Filter LFO (sine) and wow (slow) + flutter (fast); the phases are the evolution's (captured).
        const float lfo = fastSin01(mf.evo.filtPh) + mf.lfoOff;
        cutLogNow_ = cutLog_ + lfo * vc.lfoDepth + mf.cut;   // 1.65: kept (the base of each voice's own cutoff)
        cutHz_ = clamp(std::exp2(cutLogNow_), 30.0f, 19000.0f);
        vox.filter().tick(vox, vc, cutHz_, reso(vc, mf), ctrlCoef, sr_);   // touches nothing while the filter is the plain low-pass
        wowCents_ = p.wowValue(vc.wow, mf.evo.wowPh, mf.evo.flPh) + mf.wowOff;

        if (!sameBits(vc.noiseTone, noiseToneSet_))
        {
            noiseToneSet_ = vc.noiseTone;
            noiseFL_.set(vc.noiseTone, 0.35f); noiseFR_.set(vc.noiseTone * 1.07f, 0.35f);
        }
        // Noise layer follows the voices that are sounding (level fixed per tick).
        float envSum = 0.0f;
        bool lpSet = false;
        VoiceLPCoeffs lp;
        for (auto& v : vox)
            if (v.env.isActive())
            {
                if (v.role >= 0) p.bedGlide(v);            // 1.74
                if (v.age < 0x40000000u) ++v.age;   // 1.65: control ticks since the note-on (VLFO Delay)
                if (vc.fenvAmt != 0.0f) VoiceFilter::envTick(v, vc);  // 1.65 filter envelope
                if (!lpSet && !vc.fenvOn)             // 1.65: with own cutoffs per voice (voiceCut) no shared one
                {
                    lp = vox.filter().shared(v.fl, cutHz_, reso(vc, mf)); lpSet = true;
                }
                // Tuning glide and chord-tone crossfades (~1.5 s).
                v.tune += tuneCoef_ * (v.tuneT - v.tune);
                if (v.dia != v.diaT)   // 1.42 Diatonic glide (Prog Glide, like ChordProgression::cents())
                {
                    v.dia += vc.progCoef * (v.diaT - v.dia);
                    if (std::fabs(v.diaT - v.dia) < 0.01f) v.dia = v.diaT;
                }
                for (auto& s : v.slots)
                {
                    s.c += tuneCoef_ * (s.cT - s.c);
                    if (s.dia != s.diaT)
                    {
                        s.dia += vc.progCoef * (s.diaT - s.dia);
                        if (std::fabs(s.diaT - s.dia) < 0.01f) s.dia = s.diaT;
                    }
                    // Linear crossfade: a full-level tone takes ~1.5 s, then the slot is free.
                    if (s.g < s.gT) s.g = std::min(s.gT, s.g + fadeStep);
                    else if (s.g > s.gT) s.g = std::max(s.gT, s.g - fadeStep);
                    // The render ramps a0 -> a1 sample by sample (no gain steps at chunk edges).
                    s.a0 = s.a1;
                    s.a1 = s.g * chordLvl_ * 0.5f;
                }
                if (strumOn)   // 1.27: the other tones sit at 1 - Strum, the stepped one rings
                    for (int k = 0; k < kSlots; ++k)
                        v.slots[k].a1 *= 1.0f - strumAmt + strumAmt * v.strumLvl[k];
                voiceControl(vox, p, v, vc, mf, &lp);
                envSum += v.env.level() * v.vel;
            }
        noiseAmt_ = noise_ * clamp(envSum, 0.0f, 1.5f) * VoiceControls::kVoiceGain;
        drone_ = clamp(envSum, 0.0f, 1.0f);   // 1.53: the accretion disk follows the drone
        dustAmt_ = vc.dust * clamp(envSum, 0.0f, 1.0f) * VoiceControls::kVoiceGain;   // Memory: hiss + crackle

        // 1.20 Texture: mix ramp and voice pitches, only while Tex Mix (or its ramp) is not 0.
        if (tex_.wants())
        {
            tex_.tick();
            for (auto& v : vox)
                if (v.env.isActive()) tex_.setVoice(v.tx, p.texKeyHz(v));
        }
    }

    template <class E, class P>
    void renderVoices(E& vox, P& p, const VoiceControls& vc, float* outL, float* outR, int from, int n, int phase)
    {
        using namespace mpc::dsp; using namespace nebula;
    const int w1 = ((int)pos1_) & 3, w2 = ((int)pos2_) & 3;
    const float f1 = pos1_ - std::floor(pos1_), f2 = pos2_ - std::floor(pos2_);
    const bool texRun = tex_.running();   // 1.20: Texture (false at Tex Mix 0: legacy path)

    // 1.20.1 (Phase 29, CPU; same output bit for bit): the sub oscillator phases of every
    // active voice first, up to four voices side by side (each chain does exactly the adds /
    // wraps of the 1.12.2 per-voice loop), so an in-order core overlaps the add -> compare ->
    // wrap chains instead of waiting on one voice's chain at a time.
    float subP[kMaxVoices][kChunk];
    {
        int sv[kMaxVoices], ns = 0;
        for (int vi = 0; vi < kMaxVoices; ++vi) if (vox[vi].env.isActive()) sv[ns++] = vi;
#if NEBULA_SIMD
        // 1.22.2: arm64 (NEON): the sub phases of up to 8 voices in two vector registers (NebulaSimd.h,
        // same adds / wraps per lane: bit-identical).
        {
            float* ph[kMaxVoices]; float inc[kMaxVoices]; float* out[kMaxVoices];
            for (int q = 0; q < ns; ++q) { auto& v = vox[sv[q]]; ph[q] = &v.subPh; inc[q] = v.subInc; out[q] = subP[sv[q]]; }
            phaseRun(ph, inc, out, ns, n);
        }
#else
        int j = 0;
        for (; j + 4 <= ns; j += 4)
        {
            auto& v0 = vox[sv[j]]; auto& v1 = vox[sv[j + 1]]; auto& v2 = vox[sv[j + 2]]; auto& v3 = vox[sv[j + 3]];
            float p0 = v0.subPh, p1 = v1.subPh, p2 = v2.subPh, p3 = v3.subPh;
            const float d0 = v0.subInc, d1 = v1.subInc, d2 = v2.subInc, d3 = v3.subInc;
            float* t0 = subP[sv[j]]; float* t1 = subP[sv[j + 1]]; float* t2 = subP[sv[j + 2]]; float* t3 = subP[sv[j + 3]];
            for (int i = 0; i < n; ++i)
            {
                t0[i] = p0; t1[i] = p1; t2[i] = p2; t3[i] = p3;
                p0 += d0; p1 += d1; p2 += d2; p3 += d3;
                if (p0 >= 1.0f) p0 -= 1.0f;
                if (p1 >= 1.0f) p1 -= 1.0f;
                if (p2 >= 1.0f) p2 -= 1.0f;
                if (p3 >= 1.0f) p3 -= 1.0f;
            }
            v0.subPh = p0; v1.subPh = p1; v2.subPh = p2; v3.subPh = p3;
        }
        for (; j + 2 <= ns; j += 2)
        {
            auto& v0 = vox[sv[j]]; auto& v1 = vox[sv[j + 1]];
            float p0 = v0.subPh, p1 = v1.subPh;
            const float d0 = v0.subInc, d1 = v1.subInc;
            float* t0 = subP[sv[j]]; float* t1 = subP[sv[j + 1]];
            for (int i = 0; i < n; ++i)
            {
                t0[i] = p0; t1[i] = p1;
                p0 += d0; p1 += d1;
                if (p0 >= 1.0f) p0 -= 1.0f;
                if (p1 >= 1.0f) p1 -= 1.0f;
            }
            v0.subPh = p0; v1.subPh = p1;
        }
        for (; j < ns; ++j)
        {
            auto& v = vox[sv[j]];
            float* t0 = subP[sv[j]];
            for (int i = 0; i < n; ++i) { t0[i] = v.subPh; v.subPh += v.subInc; if (v.subPh >= 1.0f) v.subPh -= 1.0f; }
        }
#endif
    }

    VoiceFilter& vf = vox.filter();
    // 1.22.2 (CPU; same output bit for bit): with NEON (arm64) the voices' low-pass filters
    // run after the voice loop, all voices side by side (VoiceLP::run); each voice keeps its
    // oscillator sum (vb) and envelope gains (vg) until then, and the voices are added to the
    // output in the same order with the same expression. Mono output and arm32: as before.
#if NEBULA_SIMD
    // 1.49: the extended filter (1.31) side by side too (VoiceFilter::renderExtSb), except with the
    // comb (a delay line per voice: VoiceFilter::renderExt() voice by voice).
    const bool sideBySide = outR != outL && (!vf.ext() || !vf.combOn());
    constexpr int kSb = kMaxVoices;
#else
    const bool sideBySide = false;
    constexpr int kSb = 1;
#endif
    float vb[kSb][2][kChunk], vg[kSb][kChunk];
    int fv[kMaxVoices], nfv = 0;

    for (int vi = 0; vi < kMaxVoices; ++vi)
    {
        auto& v = vox[vi];
        if (!v.env.isActive()) continue;
        // Chord-tone slots sounding in this chunk (gains fixed per chunk, like unison).
        // Gains ramp linearly over the chunk by absolute position, so a split chunk
        // renders the same samples.
        typename E::Slot* act[kSlots]; float g0[kSlots], gd[kSlots]; int na = 0;
        for (auto& s : v.slots)
            if (s.a0 > 0.0f || s.a1 > 0.0f)
            {
                const float d = (s.a1 - s.a0) / (float)kChunk;
                act[na] = &s; g0[na] = s.a0; gd[na] = d; ++na;
            }
        // 1.12.2: the chunk is rendered oscillator by oscillator into bl / br (same sums
        // in the same order per sample as the 1.12.1 sample-by-sample loop: unison 0..n,
        // then chord tones, then the sub), then the envelope and filter run per sample.
        // Phases of every oscillator of the voice first (unison osc 1 / osc 2, then the
        // chord-tone pairs), side by side; then the shapes, oscillator by oscillator.
        constexpr int kOscs = 2 * kMaxUni + 2 * kSlots + 2;   // 1.33: + the two subharmonics
        MorphOsc* oscs[kOscs]; int no = 0;
        for (int k = 0; k < nUni_; ++k) { oscs[no++] = &v.o1[k]; oscs[no++] = &v.o2[k]; }
        for (int k = 0; k < na; ++k) { oscs[no++] = &act[k]->oL; oscs[no++] = &act[k]->oR; }
        // 1.33: the sounding subharmonics advance with the others (each lane is independent:
        // the other oscillators' phases are the same bit for bit).
        const int sh0 = no;
        if (subh1_ > 0.0f) oscs[no++] = &v.sh1;
        if (subh2_ > 0.0f) oscs[no++] = &v.sh2;
        float ph[kOscs][kChunk];
        MorphOsc::advance(oscs, no, &ph[0][0], n);
        float blS[kChunk], brS[kChunk], ya[kChunk], yb[kChunk];
        float* const bl = sideBySide ? vb[vi][0] : blS;
        float* const br = sideBySide ? vb[vi][1] : brS;
        NEBULA_VEC for (int i = 0; i < n; ++i) { bl[i] = 0.0f; br[i] = 0.0f; }
        // 1.34 Cross FM: phase offsets (cycles) for the unison oscillators of this voice.
        const bool xfmRun = xfmOn_;
        const int xsrc = xfmRun ? xfmSrc_[vi] : -1;
        float xidx[kChunk];
        if (xfmRun)
        {
            const float xd = (xfm_ - xfm0_) / (float)kChunk;
            NEBULA_VEC for (int i = 0; i < n; ++i) { const float a = xfm0_ + xd * (float)(phase + 1 + i); xidx[i] = 0.45f * a * a; }
            if (xsrc >= 0)   // Pairs / Chain: the partner's previous chunk moves both oscillators
            {
                const float* src = vox[xsrc].xfmPrev + phase;
                float off[kChunk];
                NEBULA_VEC for (int i = 0; i < n; ++i) off[i] = xidx[i] * src[i];
                for (int q = 0; q < 2 * nUni_; ++q)
                {
                    float* p = ph[q];
                    NEBULA_VEC for (int i = 0; i < n; ++i)
                    {
                        float x = p[i] + off[i];
                        if (x >= 1.0f) x -= 1.0f; else if (x < 0.0f) x += 1.0f;
                        p[i] = x;
                    }
                }
            }
        }
        for (int k = 0; k < nUni_; ++k)
        {
            if (xfmRun && xsrc < 0)
            {
                // 1.34 Self: Osc 2 (low-passed) modulates Osc 1 of the same unison pair, no delay.
                v.o2[k].renderFrom(w2, f2, ph[2 * k + 1], yb, n);
                float lp = v.xfmLpU[k];
                const float la = xfmLpA_;
                float* p = ph[2 * k];
                for (int i = 0; i < n; ++i)
                {
                    lp += la * (yb[i] - lp);
                    float x = p[i] + xidx[i] * clamp(lp, -1.5f, 1.5f);
                    if (x >= 1.0f) x -= 1.0f; else if (x < 0.0f) x += 1.0f;
                    p[i] = x;
                }
                v.xfmLpU[k] = flushDenormal(lp);
                v.o1[k].renderFrom(w1, f1, ph[2 * k], ya, n);
            }
            else
            {
                v.o1[k].renderFrom(w1, f1, ph[2 * k], ya, n);
                v.o2[k].renderFrom(w2, f2, ph[2 * k + 1], yb, n);
            }
            const float gl1 = g1L_[k], gl2 = g2L_[k], gr1 = g1R_[k], gr2 = g2R_[k];
            NEBULA_VEC for (int i = 0; i < n; ++i)
            {
                const float a = ya[i], b = yb[i];
                bl[i] += a * gl1 + b * gl2;
                br[i] += a * gr1 + b * gr2;
            }
        }
        const float sn = slotNear_, sf = slotFar_;
        for (int k = 0; k < na; ++k)
        {
            act[k]->oL.renderFrom(w1, f1, ph[2 * nUni_ + 2 * k], ya, n);
            act[k]->oR.renderFrom(w1, f1, ph[2 * nUni_ + 2 * k + 1], yb, n);
            const float gk0 = g0[k], gkd = gd[k];
            NEBULA_VEC for (int i = 0; i < n; ++i)
            {
                const float gs = gk0 + gkd * (float)(phase + 1 + i);   // same value however the chunk is split
                const float a = ya[i] * gs, b = yb[i] * gs;
                bl[i] += a * sn + b * sf;
                br[i] += a * sf + b * sn;
            }
        }
        // 1.33 subharmonics (only while their level is not 0: else no adds, the 1.32 sums).
        if (no > sh0)
        {
            float gs[2]; int ws[2]; float fs[2]; int m = 0;
            if (subh1_ > 0.0f) { gs[m] = subh1_; ws[m] = w1; fs[m] = f1; ++m; }
            if (subh2_ > 0.0f) { gs[m] = subh2_; ws[m] = w2; fs[m] = f2; ++m; }
            for (int q = 0; q < m; ++q)
            {
                oscs[sh0 + q]->renderFrom(ws[q], fs[q], ph[sh0 + q], ya, n);
                const float g = gs[q];
                NEBULA_VEC for (int i = 0; i < n; ++i) { const float s = ya[i] * g; bl[i] += s; br[i] += s; }
            }
        }
        {
            const float* sp = subP[vi];   // phases computed above
            const float sb = sub_;
            // 1.20.1: Sub 0 adds only +-0 to bl / br, which never changes them (bl / br start at
            // +0 and a sum that starts at +0 is never -0): skip the shape and the adds.
            if (sb != 0.0f && vc.subShape == 0)
                NEBULA_VEC for (int i = 0; i < n; ++i)
                {
                    const float s = sin01(sp[i]) * sb;
                    bl[i] += s; br[i] += s;
                }
            else if (sb != 0.0f)   // 1.65 Sub Shape Parabola (par01: sin01 without its refinement step)
            {
                int i = 0;
#if NEBULA_SIMD
                for (; i + 4 <= n; i += 4)   // four samples per vector (NEON on arm64)
                {
                    const nebula::F4 s = nebula::f4par01(nebula::f4load(sp + i)) * sb;
                    nebula::f4store(bl + i, nebula::f4load(bl + i) + s);
                    nebula::f4store(br + i, nebula::f4load(br + i) + s);
                }
#endif
                for (; i < n; ++i)
                {
                    const float s = par01(sp[i]) * sb;
                    bl[i] += s; br[i] += s;
                }
            }
        }
        if (texRun) tex_.render(v.tx, p.bank(), bl, br, n, phase);
        if (xfmRun)
        {
            // 1.34: this voice as a modulator (oscillator sum, mono, low-passed, scaled by its
            // envelope at the chunk start so a fading voice modulates less), read next chunk.
            const float eg = v.xfmEg, la = xfmLpA_;
            float lp = v.xfmLp;
            float* cur = v.xfmCur + phase;
            for (int i = 0; i < n; ++i)
            {
                lp += la * (0.5f * (bl[i] + br[i]) - lp);
                cur[i] = clamp(lp * eg, -1.5f, 1.5f);
            }
            v.xfmLp = flushDenormal(lp);
        }
        if (sideBySide)
        {
            auto env = v.env;
            const float vel = v.vel;
            float* const g = vg[vi];
            // In Sustain every process() returns the same sustain level: one call gives the
            // value of the whole chunk (same bits); any other stage runs sample by sample.
            int i = 0;
            if (env.stage() == AmpEnv::Stage::Sustain)
            {
                const float gs = env.process() * vel * VoiceControls::kVoiceGain;
                for (; i < n; ++i) g[i] = gs;
            }
            for (; i < n; ++i) g[i] = env.process() * vel * VoiceControls::kVoiceGain;
            v.env = env;
            fv[nfv++] = vi;
        }
        else if (vf.ext())
            vf.renderExt(v, vi, bl, br, subP[vi], outL + from, outR + from, n, phase);   // 1.31
        else
        {
            // 1.20.1 (Phase 29, CPU; same output bit for bit): envelope and filter state in
            // local copies (registers: the output stores cannot alias them), mono / stereo
            // decided once per chunk instead of per sample. Same calls, same order.
            auto env = v.env;
            VoiceLP fl = v.fl, fr = v.fr;
            const float vel = v.vel;
            float* oL = outL + from;
            if (outR != outL)
            {
                float* oR = outR + from;
                for (int i = 0; i < n; ++i)
                {
                    const float g = env.process() * vel * VoiceControls::kVoiceGain;
                    oL[i] += fl.process(bl[i]) * g;
                    oR[i] += fr.process(br[i]) * g;
                }
            }
            else
                for (int i = 0; i < n; ++i)
                {
                    const float g = env.process() * vel * VoiceControls::kVoiceGain;
                    oL[i] += fl.process(bl[i]) * g;
                }
            v.env = env; v.fl = fl; v.fr = fr;
        }
        if (!v.env.isActive()) { v.held = false; v.gate = false; v.note = -1; }
    }

#if NEBULA_SIMD
    if (nfv > 0)
    {
        if (vf.ext()) vf.renderExtSb(vox, fv, nfv, vb, subP, n, phase);   // 1.49
        else
        {
            VoiceLP* fl[2 * kMaxVoices]; float* fx[2 * kMaxVoices];
            for (int q = 0; q < nfv; ++q)
            {
                auto& v = vox[fv[q]];
                fl[2 * q] = &v.fl; fx[2 * q] = vb[fv[q]][0];
                fl[2 * q + 1] = &v.fr; fx[2 * q + 1] = vb[fv[q]][1];
            }
            VoiceLP::run(fl, fx, 2 * nfv, n);
        }
        float* oL = outL + from;
        float* oR = outR + from;
        for (int q = 0; q < nfv; ++q)
        {
            const float* yl = vb[fv[q]][0]; const float* yr = vb[fv[q]][1]; const float* g = vg[fv[q]];
            NEBULA_VEC for (int i = 0; i < n; ++i)
            {
                oL[i] += yl[i] * g[i];
                oR[i] += yr[i] * g[i];
            }
        }
    }
#endif
    if (texRun) tex_.advance(n);
    }

    void renderNoise(float* outL, float* outR, int from, int n)
    {
        using namespace mpc::dsp;
    const float nAmt = noiseAmt_;
    if (nAmt > 1.0e-6f)
    {
        // 1.20.1: generator / filter state in local copies (same calls in the same order).
        WhiteNoise nl = noiseL_, nr = noiseR_;
        SVF fl = noiseFL_, fr = noiseFR_;
        for (int i = 0; i < n; ++i)
        {
            outL[from + i] += fl.process(nl.process(), 1) * nAmt;
            if (outR != outL) outR[from + i] += fr.process(nr.process(), 1) * nAmt;
        }
        noiseL_ = nl; noiseR_ = nr; noiseFL_ = fl; noiseFR_ = fr;
    }

    // Memory dust: high-passed tape hiss + sparse crackle (~7 ticks/s), very quiet.
    const float dAmt = dustAmt_;
    if (dAmt > 1.0e-6f)
        for (int i = 0; i < n; ++i)
        {
            const float wl = dustRng_.nextBipolar(), wr = dustRng_.nextBipolar();
            dustLpL_ += 0.45f * (wl - dustLpL_); dustLpR_ += 0.45f * (wr - dustLpR_);
            if (dustRng_.next() < kCrackleThr)
            {
                const float a = 0.25f + 0.75f * dustRng_.nextFloat(), p = dustRng_.nextFloat();
                const float sgn = (dustRng_.next() & 1u) ? 1.0f : -1.0f;
                crL_ += sgn * a * (1.0f - 0.6f * p); crR_ += sgn * a * (0.4f + 0.6f * p);
            }
            outL[from + i] += ((wl - dustLpL_) * 0.03f + crL_ * 0.45f) * dAmt;
            if (outR != outL) outR[from + i] += ((wr - dustLpR_) * 0.03f + crR_ * 0.45f) * dAmt;
            crL_ *= 0.55f; crR_ *= 0.55f;
        }

    }

private:
    // Cross FM, once per chunk: depth glide, modulator low-pass, the chunk just rendered becomes the one the other
    // voices read, and the voice map (Pairs / Chain by pitch; -1 = Self). Cross FM 0 and faded out: returns at once.
    template <class E>
    void xfmTick(E& vox, const VoiceControls& vc, float ctrlCoef)
    {
        using namespace mpc::dsp; using namespace nebula;
        xfm0_ = xfm_;
        xfm_ += ctrlCoef * (vc.xfmT - xfm_);
        if (std::fabs(vc.xfmT - xfm_) < 1.0e-4f) xfm_ = vc.xfmT;
        if (xfm_ == 0.0f && xfm0_ == 0.0f) { xfmOn_ = false; return; }
        if (!xfmOn_)
        {
            for (auto& v : vox)
            {
                for (int i = 0; i < kChunk; ++i) v.xfmCur[i] = v.xfmPrev[i] = 0.0f;
                v.xfmLp = 0.0f; for (auto& u : v.xfmLpU) u = 0.0f;
            }
            xfmOn_ = true;
        }
        if (!sameBits(vc.xfmTone, xfmToneSet_))
        {
            xfmToneSet_ = vc.xfmTone;
            const float fc = std::min(150.0f * std::exp2(7.0f * vc.xfmTone), 0.45f * sr_);   // 150 Hz .. 19 kHz
            xfmLpA_ = 1.0f - std::exp(-kTwoPi * fc / sr_);
        }
        int ord[kMaxVoices], n = 0;
        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& v = vox[vi];
            xfmSrc_[vi] = -1;
            if (!v.env.isActive()) continue;
            std::memcpy(v.xfmPrev, v.xfmCur, sizeof v.xfmPrev);
            v.xfmEg = v.env.level() * v.vel;   // latched per chunk: a block split inside the chunk reads the same
            int j = n++;   // insertion by pitch (note, then slot): the same map whatever the allocation
            while (j > 0 && (vox[ord[j - 1]].note > v.note || (vox[ord[j - 1]].note == v.note && ord[j - 1] > vi))) { ord[j] = ord[j - 1]; --j; }
            ord[j] = vi;
        }
        if (vc.xfmMode == 0)
            for (int j = 0; j + 1 < n; j += 2) { xfmSrc_[ord[j]] = ord[j + 1]; xfmSrc_[ord[j + 1]] = ord[j]; }
        else if (vc.xfmMode == 1 && n > 1)
            for (int j = 0; j < n; ++j) xfmSrc_[ord[j]] = ord[(j + 1) % n];
    }

    float sr_ = 44100.0f;
    // The oscillator controls, gliding at the control rate to their targets (VoiceControls).
    float pos1_ = 2, pos2_ = 1, cents1_ = 0, cents2_ = 0, sub_ = 0, noise_ = 0, cutLog_ = 11, cutHz_ = 2000;
    float g1L_[kMaxUni] = {}, g1R_[kMaxUni] = {}, g2L_[kMaxUni] = {}, g2R_[kMaxUni] = {};
    int nUni_ = 3;                       // unison oscillators rendered (the layout's, or more while some fade out)
    float subh1_ = 0.0f, subh2_ = 0.0f;  // subharmonic levels (exactly 0 once faded out)
    float chordLvl_ = 0.6f;
    float chordDet_ = 1.0f, chordDetX_ = 0.0f;           // chord-tone detune ratio and the exponent it was made of
    float slotNear_ = 0.9f, slotFar_ = 0.4f;             // chord-tone pan gains (Spread)
    float cutLogNow_ = 11.0f;   // log2 of the cutoff before its clamp: the base of every voice's own cutoff
    float wowCents_ = 0.0f;
    float tuneCoef_ = 0.01f;
    float drone_ = 0.0f;
    // Noise layer (level fixed per tick, filters at Noise Tone) and the Memory dust.
    float noiseAmt_ = 0.0f, noiseToneSet_ = -1.0f;
    mpc::dsp::WhiteNoise noiseL_{0x1234567u}, noiseR_{0x7654321u};
    mpc::dsp::SVF noiseFL_, noiseFR_;
    float dustAmt_ = 0.0f, dustLpL_ = 0.0f, dustLpR_ = 0.0f, crL_ = 0.0f, crR_ = 0.0f;
    mpc::dsp::Xorshift32 dustRng_{0x2545F491u};
    static constexpr uint32_t kCrackleThr = 682000u;   // 2^32 * 7 / 44100: ~7 crackles per second
    // Cross FM: depth (and at the chunk start), modulator tone, its low-pass coefficient, each voice's modulator.
    float xfm_ = 0.0f, xfm0_ = 0.0f, xfmToneSet_ = -1.0f, xfmLpA_ = 1.0f;
    bool xfmOn_ = false;
    int xfmSrc_[kMaxVoices] = {};
    nebula::TexturePlayer tex_;        // Texture player (audio thread; the files are the TextureBank's)
};
