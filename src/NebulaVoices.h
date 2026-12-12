// Nebula - Hold system, MIDI / Express, voice allocation, synthesis (control tick, render).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. Moved verbatim in 1.12.4 (Phase 12).
#pragma once

// ---- Hold system -----------------------------------------------------------
inline void Nebula::handleHoldControls(const mpc::ProcessContext& ctx)
{
    if (under_) { bedHold(); return; }   // 1.74: the BED has its own latch (NebulaDuo.h)
    const bool hold = snap_.hold.hold;
    const int mode = snap_.hold.mode;
    const bool relBtn = snap_.hold.releaseBtn;

    if (mode != lastMode_)
    {
        lastMode_ = mode;
        if (mode == kModeLayer) layerCapturing_ = heldCount() == 0;
    }
    if (hold && !lastHold_)
    {
        int marked = 0;
        for (auto& v : voices_)
            if (v.env.isActive() && v.gate && !v.held) { v.held = true; ++marked; }
        layerCapturing_ = (mode == kModeLayer) && marked == 0;
        enforceHeldMax();
    }
    else if (!hold && lastHold_)
    {
        for (auto& v : voices_)
            if (v.held) { if (v.gate) v.held = false; else releaseVoice(v, true); }
    }
    lastHold_ = hold;

    if (relBtn != lastRelBtn_)
    {
        lastRelBtn_ = relBtn;
        releaseHeld();
        if (mode == kModeLayer) layerCapturing_ = true;
    }

    const bool playing = ctx.transport.valid && ctx.transport.playing;
    if (lastPlaying_ && !playing) allNotesOff();
    lastPlaying_ = playing;
    publishHeld();
}

inline void Nebula::handleMidi(const mpc::MidiEvent& ev)
{
    if (under_) { bedEvent(ev); return; }    // 1.74
    if (livePad(ev) || liveCc(ev)) return;   // 1.60 Pad Notes / CC Map (Off: nothing consumed)
    if (ev.isNoteOn()) noteOn(ev.note() & 0x7F, ev.velocity());
    else if (ev.isNoteOff())
    {
        const int n = ev.note() & 0x7F;
        if (polyPress_[n] != 0.0f) { polyPress_[n] = 0.0f; updatePolyMax(); }   // pad up: no stuck pressure
        noteOff(n);
    }
    else if (ev.isAllNotesOff()) allNotesOff();
    else if (ev.isPitchBend()) bendCents_ = (float)ev.pitchBend() / 8192.0f * 200.0f;
    else
    {
        handleExpress(ev);
        return;
    }
    publishHeld();
}

// Express (1.7): channel aftertouch (0xD0), poly aftertouch (0xA0, the loudest pressed pad
// wins) and CC 1 (mod wheel). Values only set targets; modTick smooths them.
inline void Nebula::handleExpress(const mpc::MidiEvent& ev)
{
    if (ev.isAftertouch()) chanPress_ = (float)(ev.data[1] & 0x7F) * (1.0f / 127.0f);
    else if (ev.status() == 0xA0)
    {
        polyPress_[ev.data[1] & 0x7F] = (float)(ev.data[2] & 0x7F) * (1.0f / 127.0f);
        updatePolyMax();
    }
    else if (ev.isController() && ev.controller() == 1)
        wheelT_ = (float)(ev.controllerValue() & 0x7F) * (1.0f / 127.0f);
}

inline void Nebula::updatePolyMax()
{
    float m = 0.0f;
    for (float p : polyPress_) m = std::max(m, p);
    polyMax_ = m;
}

inline float Nebula::pressureTarget() const
{
    const float x = clamp(std::max(chanPress_, polyMax_), 0.0f, 1.0f);
    if (prsCurve_ == 0) return x * (2.0f - x);   // Soft: responds early
    if (prsCurve_ == 2) return x * x;            // Hard: needs a firm press
    return x;
}

inline void Nebula::noteOn(int n, int vel)
{
    if (flySrc_ != 0 && n == flyNote_) { flyReq_ = true; return; }   // Flyby trigger note
    if (!keyDown_[n]) { keyDown_[n] = true; ++keysDown_; }
    effects_.swellTrigger();   // 1.32 Shim Mode Swell (ignored otherwise)
    const bool hold = getBool(kHold);
    if (!hold) { startVoice(n, vel, false); return; }
    switch (getInt(kHoldMode))
    {
        case kModeNormal:
            startVoice(n, vel, true);
            break;
        case kModeLatch:
            if (keysDown_ == 1) releaseHeld();          // new chord replaces the held one
            startVoice(n, vel, true);
            break;
        case kModeDrone:
        {
            Voice* h = findVoice(n, true);
            if (h && h->held) releaseVoice(*h, true);    // play a held note again: remove it
            else startVoice(n, vel, true);
            break;
        }
        case kModeLayer:
        default:
            startVoice(n, vel, layerCapturing_);
            break;
    }
    enforceHeldMax();
}

inline void Nebula::noteOff(int n)
{
    if (flySrc_ != 0 && n == flyNote_ && !keyDown_[n]) return;   // Flyby trigger note
    if (keyDown_[n]) { keyDown_[n] = false; --keysDown_; }
    for (auto& v : voices_)
    {
        if (v.note != n || !v.gate || !v.env.isActive()) continue;
        if (v.held) v.gate = false;
        else releaseVoice(v, false);
    }
    if (layerCapturing_ && keysDown_ == 0 && heldCount() > 0) layerCapturing_ = false;
}

// Transport stop, All Notes Off / All Sound Off.
inline void Nebula::allNotesOff()
{
    std::memset(keyDown_, 0, sizeof(keyDown_)); keysDown_ = 0;
    std::memset(polyPress_, 0, sizeof(polyPress_)); polyMax_ = 0.0f; chanPress_ = 0.0f;   // no stuck pressure
    const bool keepDrone = getBool(kHold) && getInt(kHoldMode) != kModeNormal;
    for (auto& v : voices_)
    {
        if (!v.env.isActive()) continue;
        if (v.held && keepDrone) { v.gate = false; continue; }
        if (v.gate || v.held) releaseVoice(v, v.held);
    }
    if (layerCapturing_ && heldCount() > 0) layerCapturing_ = false;
}

inline Nebula::Voice* Nebula::findVoice(int n, bool includeHeld)
{
    for (auto& v : voices_)
        if (v.env.isActive() && v.note == n && (includeHeld || !v.held)) return &v;
    return nullptr;
}

inline int Nebula::allocVoice(int n, bool held)
{
    if (bedAlloc_ >= 0) return bedAlloc_;   // 1.74: the BED chose it
    // Same note already sounding (and not part of a drone we must keep): reuse it.
    const bool layerDrone = getBool(kHold) && getInt(kHoldMode) == kModeLayer && !held;
    if (Voice* v = findVoice(n, !layerDrone)) return (int)(v - voices_);
    int active = 0, freeIdx = -1;
    for (int i = 0; i < kMaxVoices; ++i)
    {
        if (voices_[i].env.isActive()) ++active;
        else if (freeIdx < 0) freeIdx = i;
    }
    if (freeIdx >= 0 && active < voiceLimit_) return freeIdx;
    // Steal: oldest releasing, then oldest playing, then oldest held.
    int best = -1;
    for (int pass = 0; pass < 3 && best < 0; ++pass)
        for (int i = 0; i < kMaxVoices; ++i)
        {
            const Voice& v = voices_[i];
            if (!v.env.isActive()) continue;
            const bool ok = pass == 0 ? (!v.gate && !v.held) : (pass == 1 ? !v.held : true);
            if (ok && (best < 0 || v.order < voices_[best].order)) best = i;
        }
    return best >= 0 ? best : 0;
}

inline void Nebula::startVoice(int n, int vel, bool held)
{
    Voice& v = voices_[allocVoice(n, held)];
    const bool wasSounding = v.env.isActive();
    if (bedAlloc_ < 0 && v.role >= 0) { v.role = -1; v.gl = v.glFrom = v.glLen = v.glT = v.oc1 = v.oc2 = 0.0f; }   // 1.77: a chord voice before
    v.note = n;
    v.baseHz = midiToHz((float)n);
    v.vel = 0.55f + 0.45f * (float)clamp(vel, 1, 127) / 127.0f;
    v.gate = true;
    v.held = held;
    v.fadeRel = false;
    v.order = ++orderCounter_;
    if (!wasSounding)
    {
        v.rng.reseed(0x9E3779B9u ^ (uint32_t)(n * 7919 + orderCounter_ * 104729));
        for (int k = 0; k < kMaxUni; ++k) { v.o1[k].setPhase(v.rng.nextFloat()); v.o2[k].setPhase(v.rng.nextFloat()); }
        v.subPh = 0.0f;
        v.fl.reset(); v.fr.reset();
        for (int j = 0; j < 2; ++j) { v.drift[j] = v.driftT[j] = 0.0f; v.driftCnt[j] = 0; }
        for (auto& s : v.slots) { s.g = s.gT = s.a0 = s.a1 = 0.0f; }
        for (int k = 0; k < kSlots; ++k) v.strumEnv[k] = v.strumLvl[k] = 0.0f;   // 1.27
        // 1.31: filter 2 and comb state of the new note (the comb line only while the comb runs).
        v.f2l.reset(); v.f2r.reset(); v.combLp[0] = v.combLp[1] = 0.0f; v.combW = 0;
        v.fw.reset(); v.fwr.reset(); v.fenv = v.fenvBite = 0.0f; v.cutSet = -1.0f;   // 1.65 LP24 Warm, filter envelope
        v.sh1.setPhase(0.0f); v.sh2.setPhase(0.0f);   // 1.33: subharmonics start with the note
        // 1.34: no Cross FM signal from the voice's previous note.
        for (int i = 0; i < kChunk; ++i) v.xfmCur[i] = v.xfmPrev[i] = 0.0f;
        v.xfmLp = 0.0f; for (auto& u : v.xfmLpU) u = 0.0f;
        if (combOn_)
        {
            const int vi = (int)(&v - voices_);
            std::fill(combBuf_.begin() + (size_t)vi * 2 * (size_t)combLen_, combBuf_.begin() + (size_t)(vi + 1) * 2 * (size_t)combLen_, 0.0f);
        }
        assignTones(v, true);    // chord tones start with the note (the amp envelope fades them in)
    }
    else assignTones(v, false);
    v.swellMs = swellMs(true);   // 1.60 Swell In (0 = the note's own attack)
    // 1.65: every note-on starts the filter envelope's attack (from where it is: a retriggered voice rises from its
    // current value) and the VLFO Delay fade.
    v.fenvStage = 0; v.age = 0;
    setEnv(v, ampRel_);
    v.env.noteOn();
    updateVoiceControl(v);
    // 1.20 Texture: new grains for a new note (own random generator: v.rng is untouched), pitch now.
    if (!wasSounding) v.tx.start(n, orderCounter_);
    if (tex_.wants()) tex_.setVoice(v.tx, texKeyHz(v));
}

inline void Nebula::releaseVoice(Voice& v, bool fade)
{
    v.gate = false; v.held = false; v.fadeRel = fade;
    setEnv(v, fade ? holdFade_ : ampRel_);
    // 1.65: the filter envelope falls to 0 with the amp release (time constant release / 3).
    v.fenvStage = 2;
    v.fenvRelCoef = std::exp(-3.0f * (float)kChunk / (std::max(10.0f, fade ? holdFade_ : ampRel_) * 0.001f * sr_));
    v.env.noteOff();
}

inline void Nebula::releaseHeld()
{
    for (auto& v : voices_) if (v.held && v.env.isActive()) releaseVoice(v, true);
}

inline int Nebula::heldCount() const
{
    int c = 0;
    for (const auto& v : voices_) if (v.held && v.env.isActive()) ++c;
    return c;
}

inline void Nebula::enforceHeldMax()
{
    while (heldCount() > kMaxHeld)
    {
        Voice* oldest = nullptr;
        for (auto& v : voices_)
            if (v.held && v.env.isActive() && (!oldest || v.order < oldest->order)) oldest = &v;
        if (!oldest) break;
        releaseVoice(*oldest, true);
    }
}

// Snapshot of the held notes for saveExtraState() and the HOLD value text.
inline void Nebula::publishHeld()
{
    uint32_t notes = 0xFFFFFFFFu, vels = 0;
    int c = 0;
    for (const auto& v : voices_)
    {
        if (!(v.held && v.env.isActive()) || c >= kMaxHeld) continue;
        const int vel = clamp((int)std::lround((v.vel - 0.55f) / 0.45f * 127.0f), 1, 127);
        notes &= ~(0xFFu << (8 * c)); notes |= (uint32_t)v.note << (8 * c);
        vels |= (uint32_t)vel << (8 * c);
        ++c;
    }
    heldNotesSnap_.store(notes, std::memory_order_release);
    heldVelsSnap_.store(vels, std::memory_order_release);
    heldCountSnap_.store(c, std::memory_order_relaxed);
}

// ---- synthesis ---------------------------------------------------------------
// 1.12.2: ADSR::set() (3 exp per call) only when its arguments change; set() is a pure
// function of them, so skipping a repeat is exact. 1.35: + Decay, Sustain and the curves
// (Sustain 100 % makes the decay a single sample at 1.0 whatever its time: the 1.34 output).
inline void Nebula::setEnv(Voice& v, float rel)
{
    const float atk = v.swellMs > ampAtk_ ? v.swellMs : ampAtk_;   // 1.60 Swell In stretches the attack
    if (sameBits(atk, v.envAtk) && sameBits(rel, v.envRel) && sameBits(ampDec_, v.envDec)
        && sameBits(ampSus_, v.envSus) && sameBits(atkCurve_, v.envAc) && sameBits(relCurve_, v.envRc)) return;
    v.envAtk = atk; v.envRel = rel; v.envDec = ampDec_; v.envSus = ampSus_; v.envAc = atkCurve_; v.envRc = relCurve_;
    v.env.set(atk, ampDec_, ampSus_, rel, atkCurve_, relCurve_);
}

inline float Nebula::voiceReso() const { return clamp(reso_ + modReso_, 0.0f, 0.9f); }

// Per-voice control: pitch (drift, wow, bend), oscillator increments, filter.
inline void Nebula::updateVoiceControl(Voice& v, const VoiceLPCoeffs* lp)
{
    for (int j = 0; j < 2; ++j)
    {
        if (--v.driftCnt[j] <= 0)
        {
            v.driftT[j] = v.rng.nextBipolar();
            v.driftCnt[j] = (int)((1.0f + 3.0f * v.rng.nextFloat()) * sr_ / kChunk);   // new target every 1-4 s
        }
        v.drift[j] += driftCoef_ * (v.driftT[j] - v.drift[j]);
    }
    float common = wowCents_ + bendCents_ + v.tune + modCents_;
    if (progCents_ != 0.0f) common += progCents_;   // 1.39 chord progression
    if (bhCents_ != 0.0f) common += bhCents_;       // 1.53 Black Hole redshift
    if (v.dia != 0.0f) common += v.dia;             // 1.42 Diatonic: this note's own move
    if (v.gl != 0.0f) common += v.gl;               // 1.74 BED: gliding to its next note
    // 1.37 Vox LFO -> Pitch: each voice at its own phase (note x golden ratio), +-200 ct per unit.
    if (vlfoPitch_ != 0.0f)
    {
        float vib = clamp(200.0f * vlfoPitch_ * vlfoValue(vlfoPh_ + 0.618034 * (double)(v.role >= 0 ? v.vibNote : v.note < 0 ? 0 : v.note)), -1200.0f, 1200.0f);
        // 1.65 VLFO Delay: the vibrato fades in (smoothstep) over the delay after this voice's note-on.
        if ((float)v.age < vlfoDelayTicks_) { const float r = (float)v.age / vlfoDelayTicks_; vib *= r * r * (3.0f - 2.0f * r); }
        common += vib;
    }
    const float f1 = v.baseHz * std::exp2(((v.role >= 0 ? cents1_ + v.oc1 : cents1_) + common + v.drift[0] * drift_ * 18.0f) / 1200.0f);
    const float f2 = v.baseHz * std::exp2(((v.role >= 0 ? cents2_ + v.oc2 : cents2_) + common + v.drift[1] * drift_ * 18.0f) / 1200.0f);
    const float inv = 1.0f / sr_;
    for (int k = 0; k < nUni_; ++k)
    {
        v.o1[k].setInc(f1 * uniR1_[k] * inv);
        v.o2[k].setInc(f2 * uniR2_[k] * inv);
    }
    v.subInc = clamp(f1 * 0.5f * inv, 0.0f, 0.45f);
    if (subh1_ > 0.0f || subh1T_ > 0.0f) v.sh1.setInc(f1 * inv / (float)subh1Div_);   // 1.33
    if (subh2_ > 0.0f || subh2T_ > 0.0f) v.sh2.setInc(f2 * inv / (float)subh2Div_);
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
    if (fenvOn_) voiceCut(v);                     // 1.65: this voice's own cutoff (envelope, velocity, key)
    else if (lp) { v.fl.set(*lp); v.fr.set(*lp); v.cutSet = -1.0f; }   // control tick: computed once for all voices
    else
    {
        const VoiceLPCoeffs c = v.fl.coeffs(cutHz_, voiceReso());
        v.fl.set(c); v.fr.set(c); v.cutSet = -1.0f;
    }
}

// ---- 1.65 brass voice ------------------------------------------------------------------------
// The filter envelope of one voice, once per control tick (only while Flt Env Amt is not 0). Attack: a linear
// rise to 1 in Flt Env Atk, the Bite overshoot riding on it (Env Bite x the envelope); at the peak the overshoot
// falls back with a 40 ms time constant while the envelope falls to Flt Env Sus (time constant Fall / 3); the
// release falls to 0 with the amp release. Values in 0..2 (1 + Bite at most).
inline void Nebula::fenvTick(Voice& v)
{
    switch (v.fenvStage)
    {
        case 0:
            v.fenv += fenvAtkStep_;
            if (v.fenv >= 1.0f) { v.fenv = 1.0f; v.fenvStage = 1; v.fenvBite = std::max(v.fenvBite, fenvBite_); }
            else v.fenvBite = std::max(v.fenvBite * fenvBiteCoef_, v.fenv * fenvBite_);
            break;
        case 1:
            v.fenv = fenvSus_ + (v.fenv - fenvSus_) * fenvFallCoef_;
            v.fenvBite *= fenvBiteCoef_;
            break;
        default:
            v.fenv *= v.fenvRelCoef;
            v.fenvBite *= fenvBiteCoef_;
            if (v.fenv < 1.0e-6f) v.fenv = 0.0f;
            break;
    }
    if (v.fenvBite < 1.0e-6f) v.fenvBite = 0.0f;
}

// This voice's cutoff: the shared log cutoff (knob, filter LFO, routes) + the voice's offset in octaves (Flt Env Amt
// x the envelope, Vel Bright x velocity: +-2 octaves around velocity 64, Key Track x the note's distance from note 60
// in octaves), clamped like cutHz_. tan() only when the cutoff or the resonance moved (a held note in sustain
// with a still filter costs nothing).
inline void Nebula::voiceCut(Voice& v)
{
    float ofs = 0.0f;
    if (fenvAmt_ != 0.0f) ofs += fenvAmt_ * (v.fenv + v.fenvBite);
    if (velBright_ != 0.0f) ofs += velBright_ * 2.0f * clamp(2.0f * (v.vel - 0.55f) / 0.45f - 1.0f, -1.0f, 1.0f);
    if (keyTrack_ != 0.0f && v.note >= 0) ofs += keyTrack_ * ((float)(v.note - 60) + 0.01f * v.gl) * (1.0f / 12.0f);
    v.cutOfs = ofs;
    const float cut = clamp(std::exp2(cutLogNow_ + ofs), 30.0f, 19000.0f), reso = voiceReso();
    if (!sameBits(cut, v.cutSet) || !sameBits(reso, v.resSet))
    {
        v.cutSet = cut; v.resSet = reso;
        const VoiceLPCoeffs c = v.fl.coeffs(cut, reso);
        v.fl.set(c); v.fr.set(c);
    }
}

// Control tick on the absolute 32-sample grid: evolution, smoothing, filter LFO, wow,
// noise filter, per-voice control. Every 4th tick also the unison layout and FX values.
// 1.27 Strum, once per chunk: Strum glide, step clock (song position while playing, else free
// at the tempo), and on a new step the next chord tone of every sounding voice restarts its
// envelope; then every envelope decays (Strum Ring) and is smoothed (5 ms). Idle (Strum 0 and
// faded out): returns at once and the chord-tone gains are left as they were (bit for bit).
inline void Nebula::strumTick()
{
    if (strumAmt_ == 0.0f && strumAmtT_ == 0.0f) { strumStep_ = -1; return; }
    const float glide = (float)kChunk / (0.020f * sr_);
    if (strumAmt_ < strumAmtT_) strumAmt_ = std::min(strumAmtT_, strumAmt_ + glide);
    else if (strumAmt_ > strumAmtT_) strumAmt_ = std::max(strumAmtT_, strumAmt_ - glide);
    const double pps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
    if (starSong_)
        strumPh_ = (blockPpq_ + (double)(clock_ - blockClock_) * pps) / strumBeats_;
    else
        strumPh_ += (double)kChunk * pps / strumBeats_;
    const int64_t step = (int64_t)std::floor(strumPh_);
    const bool fire = step != strumStep_;
    strumStep_ = step;
    const float stepSmp = (float)(strumBeats_ / pps);
    // Ring: the envelope falls 60 dB in Strum Ring x one step.
    const float dec = std::exp(-6.9078f * (float)kChunk / std::max(1.0f, strumRing_ * stepSmp));
    const float att = 1.0f - std::exp(-(float)kChunk / (0.005f * sr_));
    if (arpExt_)
    {
        // 1.61 Arp upgrades: Arp Chance skips a step, Human delays it (up to 30 ms, a quarter of a step at
        // most) and varies its level, Accent makes the first step of a beat (of a bar for steps of a beat
        // or longer) louder, Ratchet repeats the step's tone 2x / 3x inside the step (each a little softer).
        if (fire)
        {
            const uint32_t sd = Stars::seed(evo_.varSeed) ^ 0x41525050u;   // "ARPP"
            const float sSec = stepSmp / sr_;
            strumDue_ = step; ratN_ = 1; ratDone_ = 0;
            strumDueAt_ = rhy_.human > 0.0f ? rhy_.human * std::min(0.25f, 0.03f / std::max(sSec, 1.0e-3f)) * Rhythm::rnd(sd, 2, step) : 0.0f;
            if (arpChance_ < 1.0f && Rhythm::rnd(sd, 0, step) >= arpChance_) strumDue_ = -1;
            else
            {
                if (ratchet_ > 0.0f && Rhythm::rnd(sd, 3, step) < ratchet_)
                    ratN_ = (ratchet_ > 0.5f && Rhythm::rnd(sd, 4, step) < 2.0f * (ratchet_ - 0.5f)) ? 3 : 2;
                float lvl = 1.0f;
                if (accent_ > 0.0f)
                {
                    const double unit = strumBeats_ < 0.999 ? 1.0 : (beatsPerBar_ > 0.0 ? beatsPerBar_ : 4.0);
                    const double at = (double)step * strumBeats_;
                    const double r = at - std::floor(at / unit) * unit;
                    if (r > 0.5 * strumBeats_ && unit - r > 0.5 * strumBeats_) lvl = 1.0f - 0.6f * accent_;
                }
                if (rhy_.human > 0.0f) lvl *= 1.0f - 0.35f * rhy_.human * Rhythm::rnd(sd, 1, step);
                ratLvl_ = lvl;
            }
        }
        const float frac = (float)(strumPh_ - (double)step);
        int hit = 0;   // 1 = the step's tone, 2 = a ratchet repeat
        float hitLvl = 1.0f;
        if (strumDue_ == step && ratDone_ < ratN_)
        {
            const float at = ratDone_ == 0 ? strumDueAt_ : std::max(strumDueAt_, (float)ratDone_ / (float)ratN_);
            if (frac >= at) { hit = ratDone_ == 0 ? 1 : 2; hitLvl = ratDone_ == 0 ? ratLvl_ : ratLvl_ * 0.8f; ++ratDone_; }
        }
        for (auto& v : voices_)
        {
            if (!v.env.isActive()) continue;
            if (hit != 0)
            {
                int idx[kSlots]; int n = 0;
                for (int k = 0; k < kSlots; ++k)
                    if (v.slots[k].gT > 0.0f)
                    {
                        int j = n++;
                        while (j > 0 && v.slots[idx[j - 1]].off > v.slots[k].off) { idx[j] = idx[j - 1]; --j; }
                        idx[j] = k;
                    }
                if (hit == 2 && v.strumLast >= 0 && v.slots[v.strumLast].gT > 0.0f) v.strumEnv[v.strumLast] = hitLvl;
                else if (n > 0)
                {
                    const int64_t s = step < 0 ? 0 : step;
                    int pos;
                    const int j = (int)(s % n);
                    switch (arpPat_)
                    {
                        case 1: pos = (j & 1) == 0 ? j / 2 : n - 1 - j / 2; break;                       // Converge
                        case 2: { const int c = n - 1 - j; pos = (c & 1) == 0 ? c / 2 : n - 1 - c / 2; break; }   // Diverge
                        case 3: { if (n < 2) { pos = 0; break; } const int t = (int)(s % (2 * n - 2)); pos = (t & 1) == 0 ? 0 : 1 + t / 2; break; }      // Thumb
                        case 4: { if (n < 2) { pos = 0; break; } const int t = (int)(s % (2 * n - 2)); pos = (t & 1) == 0 ? n - 1 : t / 2; break; }      // Pinky
                        case 5: { const int h = (n + 1) / 2; pos = j < h ? 2 * j : 2 * (j - h) + 1; break; }   // Skip
                        default:
                            if (strumMode_ == 1) pos = n - 1 - j;
                            else if (strumMode_ == 2 && n > 1) { const int p = (int)(s % (2 * n - 2)); pos = p < n ? p : 2 * n - 2 - p; }
                            else if (strumMode_ == 3) pos = (int)(Mutator::hash((uint32_t)s * 0x9E3779B9u + (uint32_t)v.note) % (uint32_t)n);
                            else pos = j;
                            break;
                    }
                    pos = clamp(pos, 0, n - 1);
                    v.strumEnv[idx[pos]] = hitLvl;
                    v.strumLast = idx[pos];
                }
            }
            for (int k = 0; k < kSlots; ++k)
            {
                v.strumLvl[k] += att * (v.strumEnv[k] - v.strumLvl[k]);
                v.strumEnv[k] *= dec;
            }
        }
        return;
    }
    for (auto& v : voices_)
    {
        if (!v.env.isActive()) continue;
        if (fire)
        {
            // Sounding chord tones, sorted by pitch (low to high).
            int idx[kSlots]; int n = 0;
            for (int k = 0; k < kSlots; ++k)
                if (v.slots[k].gT > 0.0f)
                {
                    int j = n++;
                    while (j > 0 && v.slots[idx[j - 1]].off > v.slots[k].off) { idx[j] = idx[j - 1]; --j; }
                    idx[j] = k;
                }
            if (n > 0)
            {
                int pos;
                const int64_t s = step < 0 ? 0 : step;
                if (strumMode_ == 1) pos = n - 1 - (int)(s % n);
                else if (strumMode_ == 2 && n > 1) { const int p = (int)(s % (2 * n - 2)); pos = p < n ? p : 2 * n - 2 - p; }
                else if (strumMode_ == 3) pos = (int)(Mutator::hash((uint32_t)s * 0x9E3779B9u + (uint32_t)v.note) % (uint32_t)n);
                else pos = (int)(s % n);
                v.strumEnv[idx[pos]] = 1.0f;
            }
        }
        for (int k = 0; k < kSlots; ++k)
        {
            v.strumLvl[k] += att * (v.strumEnv[k] - v.strumLvl[k]);
            v.strumEnv[k] *= dec;
        }
    }
}

// 1.31 multimode filter, once per chunk (after cutHz_): config crossfade (15 ms), Flt FM glide,
// filter 2 coefficients (once for all voices, cached) and the comb delay / feedback. With LP,
// Flt2 Off and Flt FM 0 (settled) fltExt_ is false and render() runs the 1.30 code.
inline void Nebula::fltTick()
{
    if (fltFade1_ >= 1.0f) fltPrev_ = fltCur_;
    if (fltT_ != fltCur_)
    {
        // 1.65: LP24 Warm comes in: its second stage starts from rest (the 15 ms crossfade covers it).
        if (fltT_.m1 == 5 && fltCur_.m1 != 5 && fltPrev_.m1 != 5) for (auto& v : voices_) { v.fw.reset(); v.fwr.reset(); }
        fltPrev_ = fltCur_; fltCur_ = fltT_; fltFade1_ = 0.0f;
    }
    fltFade0_ = fltFade1_;
    if (fltFade1_ < 1.0f) fltFade1_ = std::min(1.0f, fltFade1_ + (float)kChunk / (0.015f * sr_));
    fltFm0_ = fltFm_;
    fltFm_ += ctrlCoef_ * (fltFmT_ - fltFm_);
    if (std::fabs(fltFmT_ - fltFm_) < 1.0e-4f) fltFm_ = fltFmT_;
    const FltCfg& c = fltCur_; const FltCfg& p = fltPrev_;
    fltExt_ = c.m1 != 0 || c.m2 != 0 || p.m1 != 0 || p.m2 != 0 || fltFm_ != 0.0f || fltFm0_ != 0.0f || fltFade0_ < 1.0f;
    if (!fltExt_) { combOn_ = false; return; }
    if (c.m2 != 0 || p.m2 != 0)
    {
        if (!sameBits(flt2Oct_, flt2OctSet_)) { flt2OctSet_ = flt2Oct_; flt2Mul_ = std::exp2(flt2Oct_); }
        const float cut2 = clamp(cutHz_ * flt2Mul_, 20.0f, 20000.0f);
        if (!sameBits(cut2, flt2CutSet_) || !sameBits(flt2Reso_, flt2ResSet_))
        { flt2CutSet_ = cut2; flt2ResSet_ = flt2Reso_; lp2C_ = voices_[0].fl.coeffs(cut2, flt2Reso_); }
    }
    if (c.m1 == 4 || p.m1 == 4)
    {
        const float d = clamp(sr_ / clamp(cutHz_, 30.0f, 0.25f * sr_), 2.0f, (float)combLen_ / 1.6f);
        if (!combOn_)
        {
            std::fill(combBuf_.begin(), combBuf_.end(), 0.0f);
            for (auto& v : voices_) { v.combLp[0] = v.combLp[1] = 0.0f; v.combW = 0; }
            combOn_ = true; combD0_ = combD1_ = d;
        }
        else { combD0_ = combD1_; combD1_ = d; }
        combFb_ = 0.35f + 0.6f * voiceReso() / 0.9f;     // 0.35 .. 0.95 from Resonance
        combNorm_ = std::sqrt(1.0f - combFb_ * combFb_); // average gain 1
    }
    else combOn_ = false;
}

// 1.31: one voice through the extended filter (filter 1 mode, filter 2, route, Flt FM, comb),
// with the envelope, into the output: the place of the plain low-pass loop of render(). The
// previous and the current config are both computed while a change crossfades (same filter
// states: the SVF gives all its outputs at once). Flt FM: g -> g (1 + m) / (1 - m), m = depth x
// a sine at osc 1's pitch (twice the sub phase), one division per sample for both channels.
inline void Nebula::renderFilterExt(Voice& v, int vi, const float* bl, const float* br, const float* sp,
                                    float* oL, float* oR, int n, int phase)
{
    const bool stereo = oR != oL;
    const FltCfg c = fltCur_, p = fltPrev_;
    const bool fade = fltFade0_ < 1.0f;
    const float fa = fltFade0_, fd = (fltFade1_ - fltFade0_) / (float)kChunk;
    const float fm0 = fltFm0_, fmd = (fltFm_ - fltFm0_) / (float)kChunk;
    const bool fm = fltFm_ != 0.0f || fltFm0_ != 0.0f;
    const VoiceLPCoeffs k1 = v.fl.get(), k2 = lp2C_;
    const bool svf1 = c.m1 != 4 || p.m1 != 4, comb = combOn_, f2 = c.m2 != 0 || p.m2 != 0;
    // 1.65 LP24 Warm: the fixed-Q stage on filter 1's low-pass (coefficients from the same g, k = sqrt 2).
    const bool warm = c.m1 == 5 || p.m1 == 5;
    float w1c = 1.0f, w2c = 0.0f, w3c = 0.0f;
    if (warm) { w1c = 1.0f / (1.0f + k1.g * (k1.g + kWarmK)); w2c = k1.g * w1c; w3c = k1.g * w2c; }
    const int mask = combLen_ - 1;
    float* cb[2] = {nullptr, nullptr};
    if (comb) { cb[0] = &combBuf_[(size_t)vi * 2 * (size_t)combLen_]; cb[1] = cb[0] + combLen_; }
    const float cd0 = combD0_, cdd = (combD1_ - combD0_) / (float)kChunk, cfb = combFb_, cn = combNorm_;
    AmpEnv env = v.env;
    const float vel = v.vel;
    int cw = v.combW;
    for (int i = 0; i < n; ++i)
    {
        const float g = env.process() * vel * kVoiceGain;
        const float t = (float)(phase + 1 + i);
        float a1 = k1.a1, a2 = k1.a2, a3 = k1.a3, b1 = k2.a1, b2 = k2.a2, b3 = k2.a3, dm = 0.0f;
        float e1 = w1c, e2 = w2c, e3 = w3c;
        if (fm)
        {
            dm = 0.75f * (fm0 + fmd * t) * sin01(2.0f * sp[i]);
            const float u = 1.0f + dm, w = 1.0f - dm, ww = w * w;
            { const float gu = k1.g * u, inv = 1.0f / (ww + gu * (gu + k1.k * w)); a1 = ww * inv; a2 = gu * w * inv; a3 = gu * gu * inv; }
            if (f2) { const float gu = k2.g * u, inv = 1.0f / (ww + gu * (gu + k2.k * w)); b1 = ww * inv; b2 = gu * w * inv; b3 = gu * gu * inv; }
            if (warm) { const float gu = k1.g * u, inv = 1.0f / (ww + gu * (gu + kWarmK * w)); e1 = ww * inv; e2 = gu * w * inv; e3 = gu * gu * inv; }
        }
        const float f = fade ? fa + fd * t : 1.0f;
        for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
        {
            const float x = ch ? br[i] : bl[i];
            float lo = 0.0f, bd = 0.0f, cy = 0.0f, lw = 0.0f;
            if (svf1) (ch ? v.fr : v.fl).step(x, a1, a2, a3, bd, lo);
            if (warm) { float bw; (ch ? v.fwr : v.fw).step(lo, e1, e2, e3, bw, lw); }
            if (comb)
            {
                float* buf = cb[ch];
                float d = cd0 + cdd * t;
                if (fm) d *= 1.0f - 0.5f * dm;
                const float rp = (float)cw - d + (float)combLen_;
                const int r0 = (int)rp;
                const float fr = rp - (float)r0;
                const float a = buf[r0 & mask], b = buf[(r0 + 1) & mask];
                float& lp = v.combLp[ch];
                lp = flushDenormal(lp + 0.6f * (a + fr * (b - a) - lp));
                const float y = x + cfb * lp;
                buf[cw] = y;
                cy = y * cn;
            }
            auto sel1 = [&](int m) {
                switch (m) { case 0: return lo; case 1: return k1.k * bd; case 2: return x - k1.k * bd - lo;
                             case 3: return x - k1.k * bd; case 5: return lw; default: return cy; } };
            const float y1c = sel1(c.m1);
            float out;
            if (f2)
            {
                const float in2 = c.route == 0 ? y1c : x;
                float lo2 = 0.0f, bd2 = 0.0f;
                (ch ? v.f2r : v.f2l).step(in2, b1, b2, b3, bd2, lo2);
                auto comb2 = [&](const FltCfg& q, float y1) {
                    if (q.m2 == 0) return y1;
                    const float y2 = q.m2 == 1 ? lo2 : (q.m2 == 2 ? k2.k * bd2 : (q.m2 == 3 ? in2 - k2.k * bd2 - lo2 : in2 - k2.k * bd2));
                    return q.route == 0 ? y2 : 0.70710678f * (y1 + y2); };
                out = comb2(c, y1c);
                if (fade) { const float o0 = comb2(p, sel1(p.m1)); out = o0 + f * (out - o0); }
            }
            else
            {
                out = y1c;
                if (fade) { const float o0 = sel1(p.m1); out = o0 + f * (out - o0); }
            }
            (ch ? oR : oL)[i] += out * g;
        }
        if (comb) cw = (cw + 1) & mask;
    }
    v.env = env;
    v.combW = cw;
}

#if NEBULA_SIMD
// 1.49 (CPU; same output bit for bit): renderFilterExt() for every voice at once when the output is
// stereo and the comb is off (filter 1 LP / BP / HP / Notch, filter 2, route, Flt FM, the config
// crossfade). Lanes = voice channels (2q left, 2q + 1 right), four per vector register (NEON on
// arm64), two registers interleaved. Each lane runs the scalar code's operations in its order (the
// Flt FM coefficients are computed per lane: the two channels of a voice get the same values), and
// the filtered signal goes back into the voice's buffer; render() then adds it with the envelope
// gain, voice by voice, with the scalar code's expression.
inline void Nebula::renderFilterExtSb(const int* fv, int nfv, float (*vb)[2][kChunk], const float (*subP)[kChunk], int n, int phase)
{
    VoiceLP* f1[2 * kMaxVoices]; VoiceLP* f2[2 * kMaxVoices]; VoiceLP* f3[2 * kMaxVoices]; const VoiceLPCoeffs* k1[2 * kMaxVoices];
    float* xs[2 * kMaxVoices]; const float* sps[2 * kMaxVoices];
    for (int q = 0; q < nfv; ++q)
    {
        Voice& v = voices_[fv[q]];
        f1[2 * q] = &v.fl; f1[2 * q + 1] = &v.fr;
        f2[2 * q] = &v.f2l; f2[2 * q + 1] = &v.f2r;
        f3[2 * q] = &v.fw; f3[2 * q + 1] = &v.fwr;   // 1.65 LP24 Warm
        k1[2 * q] = k1[2 * q + 1] = &v.fl.get();   // as renderFilterExt(): filter 1 of both channels uses fl's
        xs[2 * q] = vb[fv[q]][0]; xs[2 * q + 1] = vb[fv[q]][1];
        sps[2 * q] = sps[2 * q + 1] = subP[fv[q]];
    }
    const int m = 2 * nfv;
    int j = 0;
    for (; m - j > 4; j += 8) filterExtRunG<2>(f1 + j, f2 + j, f3 + j, k1 + j, xs + j, sps + j, m - j < 8 ? m - j : 8, n, phase);
    if (m - j > 0) filterExtRunG<1>(f1 + j, f2 + j, f3 + j, k1 + j, xs + j, sps + j, m - j, n, phase);
}

template <int G>
inline void Nebula::filterExtRunG(VoiceLP* const* f1, VoiceLP* const* f2, VoiceLP* const* f3, const VoiceLPCoeffs* const* k1,
                                  float* const* xs, const float* const* sps, int m, int n, int phase)
{
    using nebula::F4; using nebula::f4load; using nebula::f4store; using nebula::f4splat; using nebula::f4transpose;
    constexpr int L = 4 * G;
    const FltCfg c = fltCur_, p = fltPrev_;
    const bool fade = fltFade0_ < 1.0f;
    const float fa = fltFade0_, fd = (fltFade1_ - fltFade0_) / (float)kChunk;
    const float fm0 = fltFm0_, fmd = (fltFm_ - fltFm0_) / (float)kChunk;
    const bool fm = fltFm_ != 0.0f || fltFm0_ != 0.0f;
    const bool f2on = c.m2 != 0 || p.m2 != 0;
    const bool warm = c.m1 == 5 || p.m1 == 5;   // 1.65 LP24 Warm: the fixed-Q stage after filter 1 (states f3)
    const VoiceLPCoeffs k2 = lp2C_;
    // Unused lanes: a silent filter (a2 = a3 = 0, g = 0) on silent pads; it stays at 0.
    alignas(16) float ka1[L], ka2[L], ka3[L], kg[L], kk[L], s1[L], s2[L], t1[L], t2[L], u1[L], u2[L], wa1[L], wa2[L], wa3[L];
    float padX[kChunk] = {}, padS[kChunk] = {};
    float* x[L]; const float* sp[L];
    for (int j = 0; j < L; ++j)
    {
        const bool on = j < m;
        ka1[j] = on ? k1[j]->a1 : 1.0f; ka2[j] = on ? k1[j]->a2 : 0.0f; ka3[j] = on ? k1[j]->a3 : 0.0f;
        kg[j] = on ? k1[j]->g : 0.0f; kk[j] = on ? k1[j]->k : 2.0f;
        s1[j] = on ? f1[j]->s1() : 0.0f; s2[j] = on ? f1[j]->s2() : 0.0f;
        t1[j] = on ? f2[j]->s1() : 0.0f; t2[j] = on ? f2[j]->s2() : 0.0f;
        x[j] = on ? xs[j] : padX; sp[j] = on ? sps[j] : padS;
        u1[j] = on && warm ? f3[j]->s1() : 0.0f; u2[j] = on && warm ? f3[j]->s2() : 0.0f;
        const float gw = kg[j];
        wa1[j] = 1.0f / (1.0f + gw * (gw + kWarmK)); wa2[j] = gw * wa1[j]; wa3[j] = gw * wa2[j];
    }
    // Lane-major copies of the chunk: X[i][lane] (the input, then the output), S[i][lane] (sub phase).
    alignas(16) float X[kChunk][L], S[kChunk][L];
    {
        int i = 0;
        for (; i + 4 <= n; i += 4)
            for (int g = 0; g < G; ++g)
            {
                F4 v0 = f4load(x[4 * g] + i), v1 = f4load(x[4 * g + 1] + i), v2 = f4load(x[4 * g + 2] + i), v3 = f4load(x[4 * g + 3] + i);
                f4transpose(v0, v1, v2, v3);
                f4store(&X[i][4 * g], v0); f4store(&X[i + 1][4 * g], v1); f4store(&X[i + 2][4 * g], v2); f4store(&X[i + 3][4 * g], v3);
                if (fm)
                {
                    F4 w0 = f4load(sp[4 * g] + i), w1 = f4load(sp[4 * g + 1] + i), w2 = f4load(sp[4 * g + 2] + i), w3 = f4load(sp[4 * g + 3] + i);
                    f4transpose(w0, w1, w2, w3);
                    f4store(&S[i][4 * g], w0); f4store(&S[i + 1][4 * g], w1); f4store(&S[i + 2][4 * g], w2); f4store(&S[i + 3][4 * g], w3);
                }
            }
        for (; i < n; ++i)
            for (int j = 0; j < L; ++j) { X[i][j] = x[j][i]; if (fm) S[i][j] = sp[j][i]; }
    }
    F4 A1[G], A2[G], A3[G], KG[G], KK[G], I1[G], I2[G], J1[G], J2[G], U1[G], U2[G], W1[G], W2[G], W3[G];
    for (int g = 0; g < G; ++g)
    {
        A1[g] = f4load(ka1 + 4 * g); A2[g] = f4load(ka2 + 4 * g); A3[g] = f4load(ka3 + 4 * g);
        KG[g] = f4load(kg + 4 * g); KK[g] = f4load(kk + 4 * g);
        I1[g] = f4load(s1 + 4 * g); I2[g] = f4load(s2 + 4 * g); J1[g] = f4load(t1 + 4 * g); J2[g] = f4load(t2 + 4 * g);
        U1[g] = f4load(u1 + 4 * g); U2[g] = f4load(u2 + 4 * g);
        W1[g] = f4load(wa1 + 4 * g); W2[g] = f4load(wa2 + 4 * g); W3[g] = f4load(wa3 + 4 * g);
    }
    const F4 B1 = f4splat(k2.a1), B2 = f4splat(k2.a2), B3 = f4splat(k2.a3), BG = f4splat(k2.g), BK = f4splat(k2.k);
    for (int i = 0; i < n; ++i)
    {
        const float t = (float)(phase + 1 + i);
        const float dmc = 0.75f * (fm0 + fmd * t);   // renderFilterExt(): dm = (this) * sin01(2 sp)
        const float f = fade ? fa + fd * t : 1.0f;
        for (int g = 0; g < G; ++g)
        {
            const F4 xv = f4load(&X[i][4 * g]);
            F4 a1 = A1[g], a2 = A2[g], a3 = A3[g], b1 = B1, b2 = B2, b3 = B3, e1 = W1[g], e2 = W2[g], e3 = W3[g];
            if (fm)
            {
                const F4 dm = dmc * nebula::f4sin01(2.0f * f4load(&S[i][4 * g]));
                const F4 u = 1.0f + dm, w = 1.0f - dm, ww = w * w;
                { const F4 gu = KG[g] * u, inv = 1.0f / (ww + gu * (gu + KK[g] * w)); a1 = ww * inv; a2 = gu * w * inv; a3 = gu * gu * inv; }
                if (f2on) { const F4 gu = BG * u, inv = 1.0f / (ww + gu * (gu + BK * w)); b1 = ww * inv; b2 = gu * w * inv; b3 = gu * gu * inv; }
                if (warm) { const F4 gu = KG[g] * u, inv = 1.0f / (ww + gu * (gu + kWarmK * w)); e1 = ww * inv; e2 = gu * w * inv; e3 = gu * gu * inv; }
            }
            // Filter 1 (VoiceLP::step): band bd, low lo.
            const F4 v3 = xv - I2[g];
            const F4 bd = a1 * I1[g] + a2 * v3;
            const F4 lo = I2[g] + a2 * I1[g] + a3 * v3;
            I1[g] = 2.0f * bd - I1[g];
            I2[g] = 2.0f * lo - I2[g];
            F4 lw = lo;
            if (warm)   // 1.65 LP24 Warm (VoiceLP::step on filter 1's low-pass)
            {
                const F4 w3 = lo - U2[g];
                const F4 bw = e1 * U1[g] + e2 * w3;
                lw = U2[g] + e2 * U1[g] + e3 * w3;
                U1[g] = 2.0f * bw - U1[g];
                U2[g] = 2.0f * lw - U2[g];
            }
            const F4 kv = KK[g];
            auto sel1 = [&](int mm) -> F4 {
                switch (mm) { case 0: return lo; case 1: return kv * bd; case 2: return xv - kv * bd - lo;
                              case 5: return lw; default: return xv - kv * bd; } };
            const F4 y1c = sel1(c.m1);
            F4 out;
            if (f2on)
            {
                const F4 in2 = c.route == 0 ? y1c : xv;
                const F4 u3 = in2 - J2[g];
                const F4 bd2 = b1 * J1[g] + b2 * u3;
                const F4 lo2 = J2[g] + b2 * J1[g] + b3 * u3;
                J1[g] = 2.0f * bd2 - J1[g];
                J2[g] = 2.0f * lo2 - J2[g];
                auto comb2 = [&](const FltCfg& q, F4 y1) -> F4 {
                    if (q.m2 == 0) return y1;
                    F4 y2;
                    if (q.m2 == 1) y2 = lo2;
                    else if (q.m2 == 2) y2 = BK * bd2;
                    else if (q.m2 == 3) y2 = in2 - BK * bd2 - lo2;
                    else y2 = in2 - BK * bd2;
                    if (q.route == 0) return y2;
                    return 0.70710678f * (y1 + y2); };
                out = comb2(c, y1c);
                if (fade) { const F4 o0 = comb2(p, sel1(p.m1)); out = o0 + f * (out - o0); }
            }
            else
            {
                out = y1c;
                if (fade) { const F4 o0 = sel1(p.m1); out = o0 + f * (out - o0); }
            }
            f4store(&X[i][4 * g], out);
        }
    }
    for (int g = 0; g < G; ++g)
    {
        f4store(s1 + 4 * g, I1[g]); f4store(s2 + 4 * g, I2[g]); f4store(t1 + 4 * g, J1[g]); f4store(t2 + 4 * g, J2[g]);
        f4store(u1 + 4 * g, U1[g]); f4store(u2 + 4 * g, U2[g]);
    }
    for (int j = 0; j < m; ++j) { f1[j]->setState(s1[j], s2[j]); f2[j]->setState(t1[j], t2[j]); }
    if (warm) for (int j = 0; j < m; ++j) f3[j]->setState(u1[j], u2[j]);
    {
        int i = 0;
        for (; i + 4 <= n; i += 4)
            for (int g = 0; g < G; ++g)
            {
                F4 v0 = f4load(&X[i][4 * g]), v1 = f4load(&X[i + 1][4 * g]), v2 = f4load(&X[i + 2][4 * g]), v3 = f4load(&X[i + 3][4 * g]);
                f4transpose(v0, v1, v2, v3);
                f4store(x[4 * g] + i, v0); f4store(x[4 * g + 1] + i, v1); f4store(x[4 * g + 2] + i, v2); f4store(x[4 * g + 3] + i, v3);
            }
        for (; i < n; ++i)
            for (int j = 0; j < m; ++j) x[j][i] = X[i][j];
    }
}
#endif

// 1.34 Cross FM, once per chunk: depth glide, modulator low-pass, the chunk just rendered becomes
// the one the other voices read, and the voice map (Pairs / Chain by pitch; -1 = Self). Cross FM 0
// and faded out: returns at once (render() then runs the 1.33 code).
inline void Nebula::xfmTick()
{
    xfm0_ = xfm_;
    xfm_ += ctrlCoef_ * (xfmT_ - xfm_);
    if (std::fabs(xfmT_ - xfm_) < 1.0e-4f) xfm_ = xfmT_;
    if (xfm_ == 0.0f && xfm0_ == 0.0f) { xfmOn_ = false; return; }
    if (!xfmOn_)
    {
        for (auto& v : voices_)
        {
            for (int i = 0; i < kChunk; ++i) v.xfmCur[i] = v.xfmPrev[i] = 0.0f;
            v.xfmLp = 0.0f; for (auto& u : v.xfmLpU) u = 0.0f;
        }
        xfmOn_ = true;
    }
    if (!sameBits(xfmTone_, xfmToneSet_))
    {
        xfmToneSet_ = xfmTone_;
        const float fc = std::min(150.0f * std::exp2(7.0f * xfmTone_), 0.45f * sr_);   // 150 Hz .. 19 kHz
        xfmLpA_ = 1.0f - std::exp(-kTwoPi * fc / sr_);
    }
    int ord[kMaxVoices], n = 0;
    for (int vi = 0; vi < kMaxVoices; ++vi)
    {
        Voice& v = voices_[vi];
        xfmSrc_[vi] = -1;
        if (!v.env.isActive()) continue;
        std::memcpy(v.xfmPrev, v.xfmCur, sizeof v.xfmPrev);
        v.xfmEg = v.env.level() * v.vel;   // latched per chunk: a block split inside the chunk reads the same
        int j = n++;   // insertion by pitch (note, then slot): the same map whatever the allocation
        while (j > 0 && (voices_[ord[j - 1]].note > v.note || (voices_[ord[j - 1]].note == v.note && ord[j - 1] > vi))) { ord[j] = ord[j - 1]; --j; }
        ord[j] = vi;
    }
    if (xfmMode_ == 0)
        for (int j = 0; j + 1 < n; j += 2) { xfmSrc_[ord[j]] = ord[j + 1]; xfmSrc_[ord[j + 1]] = ord[j]; }
    else if (xfmMode_ == 1 && n > 1)
        for (int j = 0; j < n; ++j) xfmSrc_[ord[j]] = ord[(j + 1) % n];
}

// 1.39 chord progression, once per 32-sample chunk: the step (chord) from the song position while
// the MPC plays (the same bar = the same chord), else from its own clock at the tempo; the target is
// the scale degree's interval from the root in the current Scale (Free = major, Min Pent = natural
// minor), folded to -5 .. +6 semitones so the drone stays in its register; progCents_ glides there.
// Off: the target is 0 and nothing is added once it got there (the 1.38 sound).
inline void Nebula::progTick()
{
    if (progPat_ != 0)
    {
        double pos;
        if (starSong_ && ppqPerSample_ > 0.0)
        {
            const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
            pos = ppq / ((beatsPerBar_ > 0.0 ? beatsPerBar_ : 4.0) * (double)progBars_) + 1.0e-7;
            progPos_ = pos;
        }
        else
        {
            pos = progPos_;
            progPos_ += progStepPerChunk_;
        }
        const int64_t step = (int64_t)std::floor(pos < 0.0 ? 0.0 : pos);
        if (step != progStep_)
        {
            progStep_ = step;
            static const int kPat[8][8] = {{0, 3}, {0, 4}, {0, 5, 3, 4}, {0, 3, 5, 4}, {0, 5, 2, 6}, {1, 4, 0, 0},
                                           {0, 3, 6, 2, 5, 1, 4, 0}, {0}};
            static const int kLen[8] = {2, 2, 4, 4, 4, 4, 8, 1};
            const int p = progPat_ - 1;
            int deg;
            if (p == 7)   // Drift: I, IV, V or vi, from a hash of the step (step 0 = I)
            {
                static const int kD[4] = {0, 3, 4, 5};
                deg = step == 0 ? 0 : kD[Mutator::hash((uint32_t)step * 0x9E3779B9u ^ 0x50524F47u) >> 30];
            }
            else deg = kPat[p][(int)(step % kLen[p])];
            progDeg_ = deg;
            progScale();
            progSemis_ = progPcs_[deg % 7] + progFold_;
            progT_ = 100.0f * (float)progSemis_;
        }
    }
    else { progT_ = 0.0f; progStep_ = -1; progDeg_ = 0; progSemis_ = 0; progFold_ = 0; }
    diaOn_ = progDia_ && progPat_ != 0 && progStep_ >= 0;   // 1.42 (assignTones sets the targets)
    if (diaOn_)   // Diatonic follows a Root / Scale change at once (Parallel waits for the next chord, as in 1.39)
    {
        progScale();
        progSemis_ = progPcs_[progDeg_ % 7] + progFold_;
        progT_ = 100.0f * (float)progSemis_;
    }
    if (progCents_ != progT_)
    {
        progCents_ += progCoef_ * (progT_ - progCents_);
        if (std::fabs(progT_ - progCents_) < 0.01f) progCents_ = progT_;
    }
    // 1.56: the layers in the key move with a Parallel progression (Diatonic: their pitch classes move
    // instead, 1.42; Off: back to 0). Same glide as progCents_, so in Parallel the two are equal.
    progLayT_ = diaOn_ ? 0.0f : progT_;
    if (progLay_ != progLayT_)
    {
        progLay_ += progCoef_ * (progLayT_ - progLay_);
        if (std::fabs(progLayT_ - progLay_) < 0.01f) progLay_ = progLayT_;
    }
    // The Strings read progLay_ from their tick ring (stageModSnapshot(); they glide on their 128 grid).
}

// 1.42 the implied 7-note scale of the progression (Scale Free = major, a 5-note scale = natural minor)
// and the fold: a degree whose root lies above the tritone moves down instead (-5 .. +6 semitones).
inline void Nebula::progScale()
{
    uint16_t mask = scaleMask_;
    int n = 0; for (int k = 0; k < 12; ++k) n += (mask >> k) & 1;
    if (n != 7) mask = n == 0 ? (uint16_t)0x0AB5 : (uint16_t)0x05AD;   // major / natural minor
    int c = 0;
    for (int k = 0; k < 12 && c < 7; ++k) if ((mask >> k) & 1) progPcs_[c++] = k;
    for (int k = 0, i = 0; k < 12; ++k) { if (i + 1 < 7 && progPcs_[i + 1] <= k) ++i; progIdx_[k] = i; }
    progFold_ = progPcs_[progDeg_ % 7] > 6 ? -12 : 0;
}

// 1.42 how far a pitch moves in Diatonic mode: progDeg_ scale steps up from its scale note (a note
// outside the scale moves with the scale note below it), with the same fold as the parallel shift.
inline int Nebula::diaShift(int pitch) const
{
    const int i = progIdx_[Harmony::pc(pitch - root_)];
    const int j = i + progDeg_ % 7;
    return progPcs_[j % 7] + (j >= 7 ? 12 : 0) - progPcs_[i] + progFold_;
}

// 1.42 Diatonic targets of a voice and its chord tones (cents beyond progCents_ / the slot's c). Just /
// Cosmic: the moved note is just to the Root, a moved chord tone pure over the moved note. Parallel or
// no step: 0 (gliding back). snapNow (note on): the voice starts at its target.
inline void Nebula::diaTargets(Voice& v, bool snapNow)
{
    if (!diaOn_ || v.note < 0)
    {
        v.diaT = 0.0f;
        for (auto& s : v.slots) s.diaT = 0.0f;
        if (snapNow) v.dia = 0.0f;
        return;
    }
    const bool just = tuning_ != 0;
    const int dn = diaShift(v.note);
    v.diaT = 100.0f * (float)(dn - progSemis_)
           + (just ? Harmony::justDev(v.note + dn - centerPc_) - Harmony::justDev(v.note - centerPc_) : 0.0f);
    if (snapNow) v.dia = v.diaT;
    for (auto& s : v.slots)
    {
        if (s.gT <= 0.0f) continue;   // fading out: keeps gliding to where it was going
        const int off2 = s.off + diaShift(v.note + s.off) - dn;
        s.diaT = 100.0f * (float)(off2 - s.off) + (just ? Harmony::justDev(off2) - Harmony::justDev(s.off) : 0.0f);
    }
}

// 1.41 binaural space, once per 32-sample chunk (after modTick() set busPan1_): the bus pan becomes an
// azimuth (pan x 1.6, clamped: Gravity's +-0.35 swing = +-50 degrees, a Pan route at +-0.63 = the
// side). Woodworth's spherical head (radius 8.75 cm): the far ear hears the mid signal
// (a / c)(theta + sin theta) later (up to 0.66 ms) and through a head-shadow low-pass (20 kHz in front
// down to ~1.8 kHz at the side) a little quieter; the near ear a little louder. 3D Depth scales both.
// The render ramps the delays across the chunk (no zipper) and keeps the side signal as it is.
inline void Nebula::binTick()
{
    bin_.tick(binOn_, clamp(busPan1_ * 1.6f, -1.0f, 1.0f), binDepth_, sr_, rearCur_);   // NebulaBinaural.h (1.44: shared with Nebula FX; 1.45: + rear)
}

inline void Nebula::controlTick()
{
    rhythmTick();   // 1.61: before the matrix (Steps source) and the layers (Euclid hits)
    modTick(true);
    // 1.53 Black Hole: only while it is (or was just) in use; Horizon 0 and no route = not called at all.
    if (bhOn_ || bhKnob_ > 0.0f || bhPress_ || bhState_ != kBhIdle || modCur_[Move::kHorizon] != 0.0f) bhTick(true);
    binTick();    // 1.41
    progTick();   // 1.39
    if (extMod_) applyExtMod();   // 1.36: routes to Texture / Water / Strum / Pulse
    starTick();
    waterTick();   // 1.22: touches no audio (the stage renders only while it runs)
    if (cos_.onT || cos_.needsRun()) cosTick();   // 1.62 Cosmos: not called at all while off and silent
    if (sky_.endT > 0.0f || sky_.satT > 0.0f || sky_.needsRun()) skyTick();   // 1.64: likewise
    if (city_.onT || city_.needsRun()) cityTick();   // 1.67 City: likewise
    evolveTick(true);
    if ((clock_ % kFxTick) == 0)
    {
        layoutUnison();
        harmonyTick();
        fxRing_[(clock_ / kFxTick) & (kRing - 1)] = fxMod_;
        colourSnapshot(colRing_[(clock_ / kFxTick) & (kRing - 1)]);
        stageModSnapshot();
    }
    const float c = ctrlCoef_;
    int nu = 0;
    for (int k = 0; k < kMaxUni; ++k)
    {
        g1L_[k] += c * (g1LT_[k] - g1L_[k]); g1R_[k] += c * (g1RT_[k] - g1R_[k]);
        g2L_[k] += c * (g2LT_[k] - g2L_[k]); g2R_[k] += c * (g2RT_[k] - g2R_[k]);
        if (g1L_[k] + g1R_[k] + g2L_[k] + g2R_[k] > 1.0e-4f) nu = k + 1;
    }
    nUni_ = nu > unison_ ? nu : unison_;
    pos1_ += c * (pos1T_ - pos1_); pos2_ += c * (pos2T_ - pos2_);
    cents1_ += c * (cents1T_ - cents1_); cents2_ += c * (cents2T_ - cents2_);
    sub_ += c * (subT_ - sub_); noise_ += c * (noiseT_ - noise_);
    // 1.33 subharmonic levels: glide, exactly 0 once faded out (then nothing renders).
    if (subh1_ != subh1T_) { subh1_ += c * (subh1T_ - subh1_); if (std::fabs(subh1T_ - subh1_) < 1.0e-5f) subh1_ = subh1T_; }
    if (subh2_ != subh2T_) { subh2_ += c * (subh2T_ - subh2_); if (std::fabs(subh2T_ - subh2_) < 1.0e-5f) subh2_ = subh2T_; }
    cutLog_ += c * (cutLogT_ - cutLog_);
    chordLvl_ += c * (chordLvlT_ - chordLvl_);
    strumTick();   // 1.27
    xfmTick();     // 1.34
    const bool strumOn = strumAmt_ > 0.0f;
    {
        const float x = det_ * modDetMul_ * 0.3f / 1200.0f;
        if (!sameBits(x, chordDetX_)) { chordDetX_ = x; chordDet_ = std::exp2(x); }   // exp2(0) = 1 = initial
    }
    const float w = clamp(spr_, 0.0f, 1.0f);
    slotNear_ = std::sqrt(0.5f + 0.5f * w); slotFar_ = std::sqrt(0.5f - 0.5f * w);

    // Filter LFO (sine) and wow (slow) + flutter (fast); phases live in evo_ (captured).
    const float lfo = fastSin01(evo_.filtPh) + lfoOff_;
    cutLogNow_ = cutLog_ + lfo * lfoDepth_ + modCut_;   // 1.65: kept (the base of each voice's own cutoff)
    cutHz_ = clamp(std::exp2(cutLogNow_), 30.0f, 19000.0f);
    fltTick();   // 1.31: touches nothing while the filter is the plain low-pass
    wowCents_ = wowValue(wow_, evo_.wowPh, evo_.flPh) + wowOff_;

    if (!sameBits(noiseTone_, noiseToneSet_))
    {
        noiseToneSet_ = noiseTone_;
        noiseFL_.set(noiseTone_, 0.35f); noiseFR_.set(noiseTone_ * 1.07f, 0.35f);
    }
    // Noise layer follows the voices that are sounding (level fixed per tick).
    float envSum = 0.0f;
    bool lpSet = false;
    VoiceLPCoeffs lp;
    for (auto& v : voices_)
        if (v.env.isActive())
        {
            if (v.role >= 0) bedGlide(v);            // 1.74
            if (v.age < 0x40000000u) ++v.age;   // 1.65: control ticks since the note-on (VLFO Delay)
            if (fenvAmt_ != 0.0f) fenvTick(v);  // 1.65 filter envelope
            if (!lpSet && !fenvOn_)             // 1.65: with own cutoffs per voice (voiceCut) no shared one
            {
                const float reso = voiceReso();
                if (!lpValid_ || !sameBits(cutHz_, lpCut_) || !sameBits(reso, lpRes_))
                { lpValid_ = true; lpCut_ = cutHz_; lpRes_ = reso; lpC_ = v.fl.coeffs(cutHz_, reso); }
                lp = lpC_; lpSet = true;
            }
            // Tuning glide and chord-tone crossfades (~1.5 s).
            v.tune += tuneCoef_ * (v.tuneT - v.tune);
            if (v.dia != v.diaT)   // 1.42 Diatonic glide (Prog Glide, like progCents_)
            {
                v.dia += progCoef_ * (v.diaT - v.dia);
                if (std::fabs(v.diaT - v.dia) < 0.01f) v.dia = v.diaT;
            }
            for (auto& s : v.slots)
            {
                s.c += tuneCoef_ * (s.cT - s.c);
                if (s.dia != s.diaT)
                {
                    s.dia += progCoef_ * (s.diaT - s.dia);
                    if (std::fabs(s.diaT - s.dia) < 0.01f) s.dia = s.diaT;
                }
                // Linear crossfade: a full-level tone takes ~1.5 s, then the slot is free.
                if (s.g < s.gT) s.g = std::min(s.gT, s.g + fadeStep_);
                else if (s.g > s.gT) s.g = std::max(s.gT, s.g - fadeStep_);
                // The render ramps a0 -> a1 sample by sample (no gain steps at chunk edges).
                s.a0 = s.a1;
                s.a1 = s.g * chordLvl_ * 0.5f;
            }
            if (strumOn)   // 1.27: the other tones sit at 1 - Strum, the stepped one rings
                for (int k = 0; k < kSlots; ++k)
                    v.slots[k].a1 *= 1.0f - strumAmt_ + strumAmt_ * v.strumLvl[k];
            updateVoiceControl(v, &lp);
            envSum += v.env.level() * v.vel;
        }
    noiseAmt_ = noise_ * clamp(envSum, 0.0f, 1.5f) * kVoiceGain;
    bhEnv_ = clamp(envSum, 0.0f, 1.0f);   // 1.53: the accretion disk follows the drone
    dustAmt_ = dust_ * clamp(envSum, 0.0f, 1.0f) * kVoiceGain;   // Memory: hiss + crackle

    // 1.20 Texture: mix ramp and voice pitches, only while Tex Mix (or its ramp) is not 0.
    if (tex_.wants())
    {
        tex_.tick();
        for (auto& v : voices_)
            if (v.env.isActive()) tex_.setVoice(v.tx, texKeyHz(v));
    }
}

inline void Nebula::render(mpc::ProcessContext& ctx, int from, int to)
{
    float* outL = ctx.outputs[0];
    float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
    while (from < to)
    {
        const int phase = (int)(clock_ % (uint64_t)kChunk);
        if (phase == 0) controlTick();
        int n = kChunk - phase;
        if (n > to - from) n = to - from;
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
            for (int vi = 0; vi < kMaxVoices; ++vi) if (voices_[vi].env.isActive()) sv[ns++] = vi;
#if NEBULA_SIMD
            // 1.22.2: arm64 (NEON): the sub phases of up to 8 voices in two vector registers (NebulaSimd.h,
            // same adds / wraps per lane: bit-identical).
            {
                float* ph[kMaxVoices]; float inc[kMaxVoices]; float* out[kMaxVoices];
                for (int q = 0; q < ns; ++q) { Voice& v = voices_[sv[q]]; ph[q] = &v.subPh; inc[q] = v.subInc; out[q] = subP[sv[q]]; }
                phaseRun(ph, inc, out, ns, n);
            }
#else
            int j = 0;
            for (; j + 4 <= ns; j += 4)
            {
                Voice& v0 = voices_[sv[j]]; Voice& v1 = voices_[sv[j + 1]]; Voice& v2 = voices_[sv[j + 2]]; Voice& v3 = voices_[sv[j + 3]];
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
                Voice& v0 = voices_[sv[j]]; Voice& v1 = voices_[sv[j + 1]];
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
                Voice& v = voices_[sv[j]];
                float* t0 = subP[sv[j]];
                for (int i = 0; i < n; ++i) { t0[i] = v.subPh; v.subPh += v.subInc; if (v.subPh >= 1.0f) v.subPh -= 1.0f; }
            }
#endif
        }

        // 1.22.2 (CPU; same output bit for bit): with NEON (arm64) the voices' low-pass filters
        // run after the voice loop, all voices side by side (VoiceLP::run); each voice keeps its
        // oscillator sum (vb) and envelope gains (vg) until then, and the voices are added to the
        // output in the same order with the same expression. Mono output and arm32: as before.
#if NEBULA_SIMD
        // 1.49: the extended filter (1.31) side by side too (renderFilterExtSb), except with the comb
        // (a delay line per voice: renderFilterExt() voice by voice).
        const bool sideBySide = outR != outL && (!fltExt_ || !combOn_);
        constexpr int kSb = kMaxVoices;
#else
        const bool sideBySide = false;
        constexpr int kSb = 1;
#endif
        float vb[kSb][2][kChunk], vg[kSb][kChunk];
        int fv[kMaxVoices], nfv = 0;

        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            Voice& v = voices_[vi];
            if (!v.env.isActive()) continue;
            // Chord-tone slots sounding in this chunk (gains fixed per chunk, like unison).
            // Gains ramp linearly over the chunk by absolute position, so a split chunk
            // renders the same samples.
            Slot* act[kSlots]; float g0[kSlots], gd[kSlots]; int na = 0;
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
            for (int i = 0; i < n; ++i) { bl[i] = 0.0f; br[i] = 0.0f; }
            // 1.34 Cross FM: phase offsets (cycles) for the unison oscillators of this voice.
            const bool xfmRun = xfmOn_;
            const int xsrc = xfmRun ? xfmSrc_[vi] : -1;
            float xidx[kChunk];
            if (xfmRun)
            {
                const float xd = (xfm_ - xfm0_) / (float)kChunk;
                for (int i = 0; i < n; ++i) { const float a = xfm0_ + xd * (float)(phase + 1 + i); xidx[i] = 0.45f * a * a; }
                if (xsrc >= 0)   // Pairs / Chain: the partner's previous chunk moves both oscillators
                {
                    const float* src = voices_[xsrc].xfmPrev + phase;
                    float off[kChunk];
                    for (int i = 0; i < n; ++i) off[i] = xidx[i] * src[i];
                    for (int q = 0; q < 2 * nUni_; ++q)
                    {
                        float* p = ph[q];
                        for (int i = 0; i < n; ++i)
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
                for (int i = 0; i < n; ++i)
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
                for (int i = 0; i < n; ++i)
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
                    for (int i = 0; i < n; ++i) { const float s = ya[i] * g; bl[i] += s; br[i] += s; }
                }
            }
            {
                const float* sp = subP[vi];   // phases computed above
                const float sb = sub_;
                // 1.20.1: Sub 0 adds only +-0 to bl / br, which never changes them (bl / br start at
                // +0 and a sum that starts at +0 is never -0): skip the shape and the adds.
                if (sb != 0.0f && subShape_ == 0)
                    for (int i = 0; i < n; ++i)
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
            if (texRun) tex_.render(v.tx, texShare_ ? *texShare_ : texBank_, bl, br, n, phase);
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
                AmpEnv env = v.env;
                const float vel = v.vel;
                float* const g = vg[vi];
                // In Sustain every process() returns the same sustain level: one call gives the
                // value of the whole chunk (same bits); any other stage runs sample by sample.
                int i = 0;
                if (env.stage() == AmpEnv::Stage::Sustain)
                {
                    const float gs = env.process() * vel * kVoiceGain;
                    for (; i < n; ++i) g[i] = gs;
                }
                for (; i < n; ++i) g[i] = env.process() * vel * kVoiceGain;
                v.env = env;
                fv[nfv++] = vi;
            }
            else if (fltExt_)
                renderFilterExt(v, vi, bl, br, subP[vi], outL + from, outR + from, n, phase);   // 1.31
            else
            {
                // 1.20.1 (Phase 29, CPU; same output bit for bit): envelope and filter state in
                // local copies (registers: the output stores cannot alias them), mono / stereo
                // decided once per chunk instead of per sample. Same calls, same order.
                AmpEnv env = v.env;
                VoiceLP fl = v.fl, fr = v.fr;
                const float vel = v.vel;
                float* oL = outL + from;
                if (outR != outL)
                {
                    float* oR = outR + from;
                    for (int i = 0; i < n; ++i)
                    {
                        const float g = env.process() * vel * kVoiceGain;
                        oL[i] += fl.process(bl[i]) * g;
                        oR[i] += fr.process(br[i]) * g;
                    }
                }
                else
                    for (int i = 0; i < n; ++i)
                    {
                        const float g = env.process() * vel * kVoiceGain;
                        oL[i] += fl.process(bl[i]) * g;
                    }
                v.env = env; v.fl = fl; v.fr = fr;
            }
            if (!v.env.isActive()) { v.held = false; v.gate = false; v.note = -1; }
        }

#if NEBULA_SIMD
        if (nfv > 0)
        {
            if (fltExt_) renderFilterExtSb(fv, nfv, vb, subP, n, phase);   // 1.49
            else
            {
                VoiceLP* fl[2 * kMaxVoices]; float* fx[2 * kMaxVoices];
                for (int q = 0; q < nfv; ++q)
                {
                    Voice& v = voices_[fv[q]];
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
                for (int i = 0; i < n; ++i)
                {
                    oL[i] += yl[i] * g[i];
                    oR[i] += yr[i] * g[i];
                }
            }
        }
#endif
        if (texRun) tex_.advance(n);
        if (starsActive_) renderStars(outL, outR, from, n, phase);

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

        // 1.22 Water: surface layers into the bus, Submerge on the bus, deep layers. Skipped
        // entirely while WATER is off and nothing rings (default): the legacy path is untouched.
        if (water_.needsRun()) water_.render(outL, outR, from, n, phase);
        // 1.62 Cosmos (NebulaCosmos.h): skipped entirely while COSMOS is off and silent (the 1.61 path).
        if (cos_.needsRun()) cos_.render(outL, outR, from, n, phase);
        // 1.64 Endless + Satellite (NebulaSky.h): skipped entirely while both are 0 and silent (the 1.63 path).
        if (sky_.needsRun()) sky_.render(outL, outR, from, n, phase);
        // 1.67 City (NebulaCity.h): skipped entirely while CITY is off and silent (the 1.66 path).
        if (city_.needsRun()) city_.render(outL, outR, from, n, phase);
        // 1.53 Black Hole layers: darkening low-pass, accretion disk, Hawking sparks (NebulaBlackHole.h).
        // Skipped entirely while Horizon is 0 and they have faded out: the 1.52 path is untouched.
        if (bh_.needsRun()) bh_.render(outL, outR, from, n, phase);
        // 1.37 Follow source: the bus level, summed sample by sample (the same whatever the block).
        if (followOn_)
        {
            if (outR != outL) for (int i = 0; i < n; ++i) followAcc_ += outL[from + i] * outL[from + i] + outR[from + i] * outR[from + i];
            else for (int i = 0; i < n; ++i) followAcc_ += 2.0f * outL[from + i] * outL[from + i];
        }

        // 1.41 Binaural: the movement stage in 3D (width and the Flyby swell as below; the pan as
        // an azimuth through binTick()'s ear delays and head shadow). Runs whenever Binaural is On.
        if (binOn_ && outR != outL)
        {
            const float dw = (busWid1_ - busWid0_) / (float)kChunk, dg = (busGain1_ - busGain0_) / (float)kChunk;
            bin_.begin((float)kChunk);
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                const float w = busWid0_ + dw * t, g = busGain0_ + dg * t;
                const float l = outL[from + i], r = outR[from + i];
                const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * w;
                float ear[2];
                bin_.ear(m, t, ear);
                outL[from + i] = (ear[0] + sd) * g;
                outR[from + i] = (ear[1] - sd) * g;
            }
        }
        // Movement bus stage: pan, width (M/S) and the Flyby level swell, ramped per sample
        // by absolute position in the chunk. Skipped entirely when neutral.
        else if (busPan0_ != 0.0f || busPan1_ != 0.0f || busWid0_ != 1.0f || busWid1_ != 1.0f
            || busGain0_ != 1.0f || busGain1_ != 1.0f)
        {
            const float dp = (busPan1_ - busPan0_) / (float)kChunk, dw = (busWid1_ - busWid0_) / (float)kChunk;
            const float dg = (busGain1_ - busGain0_) / (float)kChunk;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                const float p = busPan0_ + dp * t, w = busWid0_ + dw * t, g = busGain0_ + dg * t;
                if (outR == outL) { outL[from + i] *= g; continue; }
                const float l = outL[from + i], r = outR[from + i];
                const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * w;
                outL[from + i] = (m + sd) * std::sqrt(1.0f - p) * g;
                outR[from + i] = (m - sd) * std::sqrt(1.0f + p) * g;
            }
        }
        from += n;
        clock_ += (uint64_t)n;
    }
}
