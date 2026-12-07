// Nebula - 1.60 live performance: scenes, journey, seamless program change, set list, bar quantize,
// layer mutes, Swell In / FADE OUT, Safety, MIDI pad notes and the knob CC map.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header: Nebula.cpp
// includes it after the class definition.
//
// The glide engine. A scene, a set-list favourite and a seamless program change all move the sound
// the same way: every parameter of the set (scnSet_: everything that is the sound, not the
// performance buttons, settings or these live controls) goes from where it is to the target over a
// time, on a curve. Continuous parameters move in the host's normalised domain (log parameters in
// their logarithm, like Morph); discrete ones (waves, choices, switches) change at the half-way
// point; a mod / Express / macro depth whose route changes goes to 0 first, the route switches at
// half-way, then the depth grows to the target (a V: never a route's full depth on the wrong
// destination). The values are written on the absolute 128-sample grid (processMorph() runs the
// block in grid pieces while anything here moves), so a glide sounds the same whatever the host's
// block size. Writes are "quiet" (the atomics, no parameterChanged()): the audio thread never
// starts a parameter run or a press. Touching a gliding parameter takes it over (it leaves the glide).
//
// Off (every live parameter at its default): liveTick() reads a few parameters per block, nothing
// is written, no piece splitting, the output loop takes the 1.59 path: bit-identical to 1.59.
#pragma once

// ---- constructor ---------------------------------------------------------------------------------
inline void Nebula::liveInit()
{
    for (int i = 0; i < kNumParams; ++i) globalAt_[i] = isGlobal(i) ? 1 : 0;   // 1.77
    for (int i = 0; i < kNumParams; ++i) { scnSet_[i] = 1; progSet_[i] = 0; rt0_[i] = rt1_[i] = -1; }
    // Not the sound: the Hold system, the performance buttons, MUTATE and its settings, Morph,
    // Quality / Freeze Mode / CPU Guard, the looper, COLLAPSE, the live parameters themselves.
    for (int i : {(int)kHoldMode, (int)kHold, (int)kReleaseBtn, (int)kCapture, (int)kRecall, (int)kReEvolve,
                  (int)kFlyBtn, (int)kMutate, (int)kMutAmt, (int)kMutHarm, (int)kOutL, (int)kOutR,
                  (int)kMorphTgt, (int)kMorph, (int)kQuality, (int)kFreezeMode, (int)kMutBack, (int)kMutFwd,
                  (int)kLoopOn, (int)kLoopRec, (int)kCpuGuard, (int)kCollapse})
        scnSet_[i] = 0;
    for (int i = kLockOsc; i <= kLockMod; ++i) scnSet_[i] = 0;
    for (int i = kLiveFirst; i < kRhyFirst; ++i) scnSet_[i] = 0;   // 1.61: the rhythm parameters after them are sound
    scnSet_[kMuteCosmos] = 0;   // 1.62: a live mute (the Cosmos parameters before it are sound)
    scnSet_[kInitLayer] = 0;    // 1.63: a live pad row (a tap, never a value of the sound)
    scnSet_[kMuteCity] = 0;     // 1.67: a live mute (the City parameters before it are sound)
    for (int i = kSndType; i < kNumParams; ++i) scnSet_[i] = 0;   // 1.73: the SOUNDS page (what it shows); 1.74: DUO
    scnSet_[kMutDir] = 0;       // 1.64: a MUTATE setting (like Mutate Amt)
    // What a program change writes (parameterChanged): its values before Quality, Colour, the Sync
    // parameters (to their defaults), Grain / Strings / Texture / Water, the late values.
    for (int i = 0; i < kQuality; ++i) progSet_[i] = 1;
    for (int k = 0; k < kNumColour; ++k) progSet_[kVowel + k] = 1;
    for (int i = kLfo1Sync; i <= kOrbDiv; ++i) progSet_[i] = 1;
    for (int k = 0; k < kNumGrain; ++k) progSet_[kGrainMix + k] = 1;
    for (int k = 0; k < kNumStr; ++k) progSet_[kStrMix + k] = 1;
    for (int k = 0; k < kNumTex; ++k) progSet_[kTexMix + k] = 1;
    for (int k = 0; k < kNumWater; ++k) progSet_[kWaterOn + k] = 1;
    for (int i = kLateFirst; i < kLiveFirst; ++i) progSet_[i] = 1;
    for (int i = kRhyFirst; i < kNumParams; ++i) progSet_[i] = 1;   // 1.61 rhythm
    for (int i = 0; i < kNumParams; ++i) progSet_[i] &= scnSet_[i];
    // Routed depths: mod slots (source, destination), Express (destination), macros (destination).
    for (int s = 0; s < Move::kSlots; ++s) { rt0_[kM1Src + 3 * s + 2] = (int16_t)(kM1Src + 3 * s); rt1_[kM1Src + 3 * s + 2] = (int16_t)(kM1Src + 3 * s + 1); }
    for (int r = 0; r < 4; ++r) rt0_[kPrsDst1 + 2 * r + 1] = (int16_t)(kPrsDst1 + 2 * r);
    for (int k = 0; k < 12; ++k) rt0_[kMac1DstA + 2 * k + 1] = (int16_t)(kMac1DstA + 2 * k);
    for (int s = 0; s < 8; ++s)
    {
        scnHas_[s].store(false, std::memory_order_relaxed);
        for (int i = 0; i < kNumParams; ++i) scn_[s][i].store(0.0f, std::memory_order_relaxed);
    }
}

// ---- helpers -----------------------------------------------------------------------------------------
// A parameter write that is not a press, not a run, no parameterChanged() (any thread).
inline void Nebula::quiet(int i, float plain)
{
    values_[(size_t)i]->store(param(i).toNormalised(plain), std::memory_order_relaxed);
}

inline float Nebula::liveCurve(int c, float p) const
{
    p = clamp(p, 0.0f, 1.0f);
    switch (c)
    {
        case 0: return p;                                  // Linear
        case 2: return p * p;                              // Slow In
        case 3: return 1.0f - (1.0f - p) * (1.0f - p);     // Slow Out
        case 4:                                            // Hold: still, then a smooth move at the end
        {
            const float f = glHoldF_, a = 1.0f - f;
            if (p <= a) return 0.0f;
            const float q = (p - a) / f;
            return q * q * (3.0f - 2.0f * q);
        }
        default: return p * p * (3.0f - 2.0f * p);         // Smooth
    }
}

// Every parameter of the scene set as it is now, into scene s (0..7). Any thread.
inline void Nebula::storeScene(int s)
{
    for (int i = 0; i < kNumParams; ++i) scn_[s][i].store(getNormalised(i), std::memory_order_relaxed);
    scnHas_[s].store(true, std::memory_order_release);
}

// A new glide from the values now to `to` (normalised, indexed by parameter) for the parameters
// with set[i] != 0, over `sec` seconds on curve `curve`, starting at grid sample `start`.
// sec <= 0: the targets are written at once (Jump). Audio thread (or reset(), audio stopped).
inline void Nebula::glideTo(const float* to, const uint8_t* set, float sec, int curve, uint64_t start)
{
    exDrop();   // 1.76: the slots become the new sound's
    glN_ = 0;
    for (int i = 0; i < kNumParams; ++i)
    {
        if (!set[i]) continue;
        const float from = getNormalised(i), t = to[i];
        uint8_t kind = param(i).kind == mpc::Param::Kind::Float ? 1 : 2;
        bool routeMoves = false;
        if (rt0_[i] >= 0)
        {
            const int a = rt0_[i], b = rt1_[i];
            routeMoves = (set[a] && getNormalised(a) != to[a]) || (b >= 0 && set[b] && getNormalised(b) != to[b]);
            if (routeMoves) kind = 3;
        }
        if (from == t && !routeMoves) continue;
        glFrom_[i] = from; glTo_[i] = t; glLast_[i] = from; glKind_[i] = kind;
        glIdx_[glN_++] = (int16_t)i;
    }
    glCurve_ = clamp(curve, 0, 4);
    if (sec <= 0.0f || glN_ == 0)
    {
        for (int k = 0; k < glN_; ++k)
        {
            const int i = glIdx_[k];
            values_[(size_t)i]->store(glTo_[i], std::memory_order_relaxed);
            if (i == kTexSlot) texMissing_.store(-1, std::memory_order_relaxed);
        }
        glN_ = 0; glActive_ = false;
        dispReq_ = true;
        return;
    }
    glStart_ = start;
    glLen_ = (double)sec * (double)sr_;
    glActive_ = true;
    glP_ = 0.0f;
}

// The glide's values at grid sample gc (on or after the start), written where they changed.
inline void Nebula::glideStep(uint64_t gc)
{
    const double p = gc <= glStart_ ? 0.0 : (double)(gc - glStart_) / glLen_;
    const bool end = p >= 1.0;
    const float s = end ? 1.0f : liveCurve(glCurve_, (float)p);
    glP_ = (float)std::min(1.0, p);
    for (int k = 0; k < glN_; ++k)
    {
        const int i = glIdx_[k];
        if (glKind_[i] == 0) continue;
        const float cur = getNormalised(i);
        if (cur != glLast_[i]) { glKind_[i] = 0; continue; }   // taken over by a knob / Q-Link / MUTATE
        float n;
        if (end) n = glTo_[i];
        else if (glKind_[i] == 1) n = glFrom_[i] + (glTo_[i] - glFrom_[i]) * s;
        else if (glKind_[i] == 2) n = s >= 0.5f ? glTo_[i] : glFrom_[i];
        else
        {   // V: the depth to 0, the route switches half-way, then the depth to the target
            const float z = param(i).toNormalised(0.0f);
            n = s < 0.5f ? glFrom_[i] + (z - glFrom_[i]) * (2.0f * s) : z + (glTo_[i] - z) * (2.0f * s - 1.0f);
        }
        if (n != cur)
        {
            values_[(size_t)i]->store(n, std::memory_order_relaxed);
            glLast_[i] = n;
            if (i == kTexSlot) texMissing_.store(-1, std::memory_order_relaxed);
        }
    }
    if (end) { glActive_ = false; glN_ = 0; dispReq_ = true; }
}

// Samples from the start of this piece to the next Quantize line (0 = act now: Quantize Off, or the
// MPC is not playing, or the line is inside this piece).
inline int64_t Nebula::liveBarIn(const mpc::ProcessContext& ctx) const
{
    const int q = clamp(getInt(kQuantize), 0, 4);
    const mpc::Transport& t = ctx.transport;
    if (q == 0 || !(t.valid && t.playing && t.ppqValid && t.tempoValid && t.bpm > 1.0)) return 0;
    static const double kBars[4] = {1.0, 2.0, 4.0, 8.0};
    const int num = t.timeSigNumerator > 0 ? t.timeSigNumerator : 4;
    const int den = t.timeSigDenominator > 0 ? t.timeSigDenominator : 4;
    const double len = kBars[q - 1] * (double)num * 4.0 / (double)den;
    const double next = std::ceil(t.ppqPos / len - 1.0e-9) * len;
    const double pps = t.bpm / 60.0 / ctx.sampleRate;
    const int64_t d = (int64_t)std::llround((next - t.ppqPos) / pps);
    return d < (int64_t)ctx.numFrames ? 0 : d;
}

inline bool Nebula::liveWaits() const
{
    return getInt(kQuantize) != 0 && songPlaying_.load(std::memory_order_relaxed);
}

inline void Nebula::journeyStop(bool done)
{
    if (getBool(kJourney)) quiet(kJourney, 0.0f);
    jLast_ = false;
    if (jRun_ && glActive_) { glActive_ = false; glN_ = 0; }   // the sound stays where it is
    jRun_ = false;
    jState_.store(done ? 3 : 0, std::memory_order_relaxed);
    dispReq_ = true;
}

// Scenes 1..4 that are stored, in order; the journey needs two.
inline void Nebula::journeyStart(uint64_t gc)
{
    jN_ = 0;
    for (int s = 0; s < 4; ++s) if (scnHas_[s].load(std::memory_order_acquire)) jSeq_[jN_++] = s;
    if (jN_ < 2) { jRun_ = false; jState_.store(2, std::memory_order_relaxed); dispReq_ = true; return; }
    jRun_ = true; jPos_ = -1;
    float to[kNumParams];
    for (int i = 0; i < kNumParams; ++i) to[i] = scn_[jSeq_[0]][i].load(std::memory_order_relaxed);
    glideTo(to, scnSet_, get(kSceneGlide), 1, gc);
    quiet(kScene, (float)(jSeq_[0] + 1));
    jState_.store(1, std::memory_order_relaxed);
    dispReq_ = true;
}

// The glide of a leg ended: the next leg (or the end).
inline void Nebula::journeyNext(uint64_t gc)
{
    ++jPos_;
    const bool loop = getBool(kJrnyLoop);
    if (jPos_ >= jN_ - 1 && !loop) { journeyStop(true); return; }
    if (jPos_ >= jN_) jPos_ = 0;
    const int from = jSeq_[jPos_], to = jSeq_[(jPos_ + 1) % jN_];
    if (!scnHas_[to].load(std::memory_order_acquire)) { journeyStop(false); return; }
    const float sec = clamp(get(kLeg1Time + from), 1.0f, 20.0f) * 60.0f;
    const int curve = clamp(getInt(kLeg1Curve + from), 0, 4);
    glHoldF_ = clamp(get(kSceneGlide) / sec, 0.05f, 1.0f);
    float t[kNumParams];
    for (int i = 0; i < kNumParams; ++i) t[i] = scn_[to][i].load(std::memory_order_relaxed);
    glideTo(t, scnSet_, sec, curve, gc);
    if (!glActive_) { glActive_ = true; glN_ = 0; glStart_ = gc; glLen_ = (double)sec * (double)sr_; }   // nothing differs: the leg still takes its time
    jFrom_ = from; jTo_ = to;
    quiet(kScene, (float)(from + 1));
    dispReq_ = true;
}

// ---- 1.73 SOUNDS page ----------------------------------------------------------------------------------
inline void Nebula::soundInit()
{
    sndType_.assign(progNames_.size(), -1);
    sndSlot_.assign(progNames_.size(), 0);
    sndLabel_.assign(progNames_.size(), "");
    for (const nebsounds::Sound& s : nebsounds::kSounds)
        for (size_t p = 0; p < progNames_.size(); ++p)
            if (progNames_[p] == s.program && sndType_[p] < 0 && sndN_[s.type] < nebsounds::kSndSlots)
            {
                sndProg_[s.type][sndN_[s.type]++] = (int)p;
                sndType_[p] = s.type; sndSlot_[p] = sndN_[s.type]; sndLabel_[p] = s.label;
                break;
            }
}

// Any thread (quiet writes only).
inline void Nebula::soundView(int type)
{
    const size_t pr = (size_t)sndShown();
    const int slot = pr < sndType_.size() && sndType_[pr] == type ? sndSlot_[pr] : 0;
    quiet(kSndType, (float)type);
    quiet(kSndPage, (float)(slot ? (slot - 1) / nebsounds::kPerPage : 0));
    quiet(kSound, (float)slot);
}

inline void Nebula::soundSync(int pr)
{
    if (pr < 0 || pr >= (int)sndType_.size()) return;
    sndCur_.store(pr, std::memory_order_relaxed);
    soundView(sndType_[(size_t)pr] < 0 ? getInt(kSndType) : sndType_[(size_t)pr]);
}

// A set-list favourite (1..8). Audio thread.
inline void Nebula::favGo(int f, uint64_t start)
{
    const int pr = clamp(getInt(kFav1 + f - 1), 0, morph_.numPrograms() - 1);
    progGo(pr, start);
    soundSync(pr);
}

// Change to program pr, gliding over Seamless (0: at once). Audio thread.
inline void Nebula::progGo(int pr, uint64_t start)
{
    pr = clamp(pr, 0, morph_.numPrograms() - 1);
    float to[kNumParams];
    for (int i = 0; i < kNumParams; ++i) to[i] = progSet_[i] ? morph_.progNorm(pr, i) : 0.0f;
    if (jRun_) journeyStop(false);
    uint8_t set[kNumParams];
    std::memcpy(set, progSet_, sizeof set);
    if (duoKey_) for (int i : kDuoKey) set[i] = 0;   // 1.74: with DUO on the key stays
    glideTo(to, set, seamSec(), 1, start);
    currentProgram_ = pr; liveProg_ = pr;
    if (getInt(kScene) != 0) quiet(kScene, 0.0f);
    dispReq_ = true;
}

inline void Nebula::sceneGo(int s, uint64_t start)
{
    if (s < 1 || s > 8 || !scnHas_[s - 1].load(std::memory_order_acquire)) return;
    float to[kNumParams];
    for (int i = 0; i < kNumParams; ++i) to[i] = scn_[s - 1][i].load(std::memory_order_relaxed);
    glideTo(to, scnSet_, get(kSceneGlide), 1, start);
    quiet(kScene, (float)s);
    dispReq_ = true;
}

// ---- audio thread: start of every block / piece (before readParams) ----------------------------------
inline void Nebula::liveTick(const mpc::ProcessContext& ctx)
{
    const uint64_t gc = clock_ - clock_ % (uint64_t)kFxTick;
    const mpc::Transport& tr = ctx.transport;
    songPlaying_.store(tr.valid && tr.playing && tr.ppqValid, std::memory_order_relaxed);
    {   // MIDI pads / knobs: their note / CC range (read once per block)
        static const int kCcBase[4] = {-1, 70, 20, 102};
        padBase_ = padBaseNow();
        ccBase_ = kCcBase[clamp(getInt(kCcMap), 0, 3)];
    }
    liveProg_ = currentProgram();

    // Requests from the UI thread / the pads: wait for the bar (Quantize), else act now.
    const int sReq = sceneReq_.exchange(0, std::memory_order_acq_rel);
    if (sReq > 0) { pendScene_ = sReq; if (jRun_) journeyStop(false); }
    const int fReq = favReq_.exchange(0, std::memory_order_acq_rel);
    if (fReq > 0) { pendFav_ = fReq; pendSnd_ = pendPair_ = 0; }
    const int nReq = sndReq_.exchange(0, std::memory_order_acq_rel);   // 1.73: the last tap wins
    if (nReq > 0) { pendSnd_ = nReq; pendFav_ = 0; pendPair_ = 0; }
    const int pReq = under_ ? 0 : top_->pairReq_.exchange(0, std::memory_order_acq_rel);   // 1.75
    if (pReq > 0) { pendPair_ = pReq; pendSnd_ = pendFav_ = 0; }
    else if (!under_ && pendPair_ == 0) top_->pairCheck();
    if (mutReq_.exchange(false, std::memory_order_acq_rel)) pendMut_ = true;
    if (pendScene_ || pendFav_ || pendSnd_ || pendPair_ || pendMut_ || colPend_)
    {
        const int64_t d = liveBarIn(ctx);
        pendWait_ = d > 0;
        if (d == 0)
        {
            if (pendFav_) { favGo(pendFav_, gc); pendFav_ = 0; }
            if (pendSnd_) { progGo(pendSnd_ - 1, gc); pendSnd_ = 0; }   // the page shows it since the tap
            if (pendPair_) { top_->pairGo(pendPair_ - 1, gc); pendPair_ = 0; }
            if (pendScene_) { sceneGo(pendScene_, gc); pendScene_ = 0; }
            if (colPend_) { bhPress_ = true; colPend_ = false; }
            if (pendMut_)
            {
                pendMut_ = false;
                if (!mutating_.exchange(true, std::memory_order_acquire))
                {
                    mutate();
                    mutating_.store(false, std::memory_order_release);
                }
            }
        }
    }
    else pendWait_ = false;

    // Journey: JOURNEY switched on / off; the next leg when one ends.
    {
        const bool jb = getBool(kJourney);
        if (jb != jLast_)
        {
            jLast_ = jb;
            if (jb) journeyStart(gc);
            else { jRun_ = false; if (glActive_) { glActive_ = false; glN_ = 0; } jState_.store(0, std::memory_order_relaxed); dispReq_ = true; }
        }
        else if (jb && !jRun_ && jState_.load(std::memory_order_relaxed) == 2) journeyStart(gc);   // waiting for scenes
    }
    if (glActive_) glideStep(gc);
    exTick();   // 1.76
    if (jRun_ && !glActive_) journeyNext(gc);

    // Layer mutes: each gain moves to 0 / 1 in Mute Fade (on the grid clock).
    {
        float t[kMutes];
        bool need = false;
        for (int k = 0; k < kMutes; ++k) { t[k] = getBool(muteParam(k)) ? 0.0f : 1.0f; need = need || muteG_[k] != t[k]; }   // 1.62: + Cosmos
        const double dt = (double)(gc - muteClock_);
        muteClock_ = gc;
        bool moving = false;
        if (need)
        {
            const float step = (float)(dt / ((double)clamp(get(kMuteFade), 0.1f, 10.0f) * (double)sr_));
            for (int k = 0; k < kMutes; ++k)
            {
                float& g = muteG_[k];
                if (g < t[k]) g = std::min(t[k], g + step);
                else if (g > t[k]) g = std::max(t[k], g - step);
                moving = moving || g != t[k];
            }
        }
        muteMoving_ = moving;
        // 1.63: which mutes are fading (their pad texts); a change asks the MPC to redraw.
        int ms = 0;
        for (int k = 0; k < kMutes; ++k) if (muteG_[k] != t[k]) ms |= 1 << k;
        if (ms != muteSnap_.load(std::memory_order_relaxed)) { muteSnap_.store(ms, std::memory_order_relaxed); dispReq_ = true; }
    }

    if (!inner_ && !duoRun_) outTick();   // 1.77: with DUO, duoPiece() does it
    // Seamless: what the sound was, for a program change (reset() glides from it).
    if (getNormalised(kSeamless) > 0.0f || under_)   // 1.77: the BED always glides
    {
        for (int i = 0; i < kNumParams; ++i) if (progSet_[i]) prevNorm_[i] = getNormalised(i);
        prevValid_ = true;
    }
    else prevValid_ = false;

    // Value texts (UI thread) and the MPC's redraw: the knobs move with a glide, the texts count down.
    sceneSnap_.store((glActive_ && !jRun_ ? 1000 + (int)(glP_ * 100.0f) : 0) + (pendScene_ && pendWait_ ? 2000 : 0), std::memory_order_relaxed);
    {   // 1.63: MUTATE / COLLAPSE waiting for the bar line (their texts say "Next bar")
        const int w = (pendWait_ && pendMut_ ? 1 : 0) | (pendWait_ && colPend_ ? 2 : 0) | (pendWait_ && pendSnd_ ? 4 : 0) | (pendWait_ && pendPair_ ? 8 : 0);
        if (w != barSnap_.load(std::memory_order_relaxed)) { barSnap_.store(w, std::memory_order_relaxed); dispReq_ = true; }
    }
    if (jRun_)
    {
        const double left = glActive_ ? std::max(0.0, glLen_ * (1.0 - (double)glP_)) / (double)sr_ : 0.0;
        jSecs_.store((int)std::ceil(left), std::memory_order_relaxed);
        jLeg_.store(jPos_ < 0 ? 100 + jSeq_[0] : (jFrom_ * 10 + jTo_), std::memory_order_relaxed);
    }
    dispMove_ = glActive_ || jRun_;
    if (top_->duoRun_) return;   // 1.77: duoDisplay()
    // At most every 0.1 s on a change (a scene reached, a mute, a pad), every second while gliding.
    const bool moving = glActive_ || jRun_ || fdRun_;
    const bool tick = moving && clock_ >= dispTick_;
    if ((tick || dispReq_.load(std::memory_order_relaxed)) && clock_ >= dispNext_)
    {
        dispReq_.store(false, std::memory_order_relaxed);
        dispNext_ = clock_ + (uint64_t)(0.1f * sr_);
        if (tick) dispTick_ = clock_ + (uint64_t)sr_;
        requestDisplayUpdate();
    }
}

// FADE OUT and Safety: the shared output stage (the outer instance). Start of every block / piece.
inline void Nebula::outTick()
{
    // FADE OUT: switched on = fade to silence in Fade Time; off = back in max(Swell In, 2 s).
    {
        const bool fo = getBool(kFadeOut);
        if (fo != fadeLast_)
        {
            fadeLast_ = fo;
            const float sec = fo ? clamp(get(kFadeTime), 5.0f, 120.0f) : std::max(2.0f, get(kSwellIn));
            fdRate_ = (fo ? 1.0f : -1.0f) / (sec * sr_);
            fdRun_ = fo || fdU_ > 0.0f;
            fdDone_ = false;
            dispReq_ = true;
        }
    }
    // Safety: on / off (off: its state starts again when turned on).
    {
        const bool sf = getBool(kSafety);
        if (sf && !safetyOn_) { sfEnv_ = 0.0f; sfRef_ = 1.0f; sfG_ = 1.0f; }
        safetyOn_ = sf;
    }
    liveOut_ = fdRun_ || safetyOn_;
    if (fdRun_) fadeSnap_.store(fadeLast_ ? (fdU_ >= 1.0f ? -1 : (int)std::ceil((1.0f - fdU_) / (fdRate_ * sr_)))
                                          : 10000 + (int)std::ceil(fdU_ / (-fdRate_ * sr_)), std::memory_order_relaxed);
    else fadeSnap_.store(0, std::memory_order_relaxed);
}

inline bool Nebula::liveMoving() const
{
    return glActive_ || jRun_ || muteMoving_ || (pendWait_ && (pendScene_ || pendFav_ || pendSnd_ || pendPair_ || pendMut_ || colPend_))
        || sceneReq_.load(std::memory_order_relaxed) != 0 || favReq_.load(std::memory_order_relaxed) != 0
        || sndReq_.load(std::memory_order_relaxed) != 0 || pairReq_.load(std::memory_order_relaxed) != 0
        || exReq_.load(std::memory_order_relaxed) >= 0 || mutReq_.load(std::memory_order_relaxed);
}

// ---- reset() -----------------------------------------------------------------------------------------
// hard / newState: an opened instance or a loaded project (no glide, no journey, never silent).
// Otherwise: a program change (or a resume): the journey stops; with Seamless the sound glides from
// what it was to the new program (tails and held notes went on anyway: a program change is no reset).
inline void Nebula::liveReset(bool fresh)
{
    const uint64_t gc = clock_ - clock_ % (uint64_t)kFxTick;
    lastSetList_ = getInt(kSetList);
    if (fresh)
    {
        glActive_ = false; glN_ = 0; jRun_ = false; jLast_ = false;
        if (getBool(kJourney)) quiet(kJourney, 0.0f);
        if (getBool(kFadeOut) && !engOnly_) quiet(kFadeOut, 0.0f);
        if (getBool(kStore)) quiet(kStore, 0.0f);
        jState_.store(0, std::memory_order_relaxed);
        if (!engOnly_) { fadeLast_ = false; fdU_ = 0.0f; fdRun_ = false; fdDone_ = false; safetyOn_ = false; liveOut_ = false; }
        pendScene_ = pendFav_ = pendSnd_ = pendPair_ = 0; pendMut_ = colPend_ = pendWait_ = false;
        sceneReq_.store(0, std::memory_order_relaxed); favReq_.store(0, std::memory_order_relaxed);
        sndReq_.store(0, std::memory_order_relaxed); if (!engOnly_) pairReq_.store(0, std::memory_order_relaxed);
        exReset();                     // 1.76
        soundSync(currentProgram());   // 1.73: the SOUNDS page opens on the project's program
        for (int k = 0; k < kMutes; ++k) muteG_[k] = getBool(muteParam(k)) ? 0.0f : 1.0f;
        muteClock_ = gc; muteMoving_ = false;
        swEnd_ = 0;
        prevValid_ = false;
        liveProg_ = currentProgram();
        dispReq_ = true;
        return;
    }
    const bool progChanged = currentProgram() != liveProg_;
    bool differs = false;
    if (prevValid_)
        for (int i = 0; i < kNumParams && !differs; ++i) differs = progSet_[i] && prevNorm_[i] != getNormalised(i);
    if (progChanged) { pendSnd_ = pendPair_ = 0; soundSync(currentProgram()); }   // 1.73: the MPC's own list moves the SOUNDS page
    if (!progChanged && !differs) return;   // a resume: nothing changed
    liveProg_ = currentProgram();
    if (jRun_ || getBool(kJourney)) journeyStop(false);
    glActive_ = false; glN_ = 0;
    if (getInt(kScene) != 0) quiet(kScene, 0.0f);
    if (prevValid_ && differs)
    {
        float to[kNumParams];
        for (int i = 0; i < kNumParams; ++i)
        {
            to[i] = getNormalised(i);
            if (progSet_[i]) values_[(size_t)i]->store(prevNorm_[i], std::memory_order_relaxed);
        }
        glideTo(to, progSet_, seamSec(), 1, gc);
    }
    dispReq_ = true;
}

// ---- parameterChanged() (any thread) -----------------------------------------------------------------
inline void Nebula::liveParamChanged(int index, float plain, bool inRun)
{
    if (inRun || loadingState_.load(std::memory_order_acquire) || adopting_.load(std::memory_order_relaxed)) return;
    if (index == kDuoChords) { quiet(kBedFrom, (float)fromChords((int)std::lround(plain))); return; }   // 1.77: old automation
    if (index >= kSetBed)
    {   // 1.77 (the outer instance)
        if (index == kSetBed) { if (plain >= 0.5f) { quiet(kSetBed, 0.0f); const int m = msg_.load(std::memory_order_relaxed); if (m != kMsgBusy && m != kMsgDone) setReq_.store(true, std::memory_order_release); } }
        else if (index == kEdit) editTo(plain >= 0.5f);
        else if (index == kNewChord && !getBool(kDuo)) quiet(kNewChord, 0.0f);
        else if (index == kDuoView) viewShow();   // shows, never sets
        requestDisplayUpdate();
        return;
    }
    if (index == kScene)
    {
        const int s = (int)std::lround(plain);
        if (s < 1 || s > 8) return;
        if (getBool(kStore))
        {
            storeScene(s - 1);
            quiet(kStore, 0.0f);
            sceneShown_.store(s, std::memory_order_relaxed);   // the sound now is this scene
            requestDisplayUpdate();
            return;
        }
        if (!scnHas_[s - 1].load(std::memory_order_acquire))
        {   // an empty scene: nothing to glide to (the pad shows the scene that plays)
            quiet(kScene, (float)sceneShown_.load(std::memory_order_relaxed));
            requestDisplayUpdate();
            return;
        }
        sceneShown_.store(s, std::memory_order_relaxed);
        sceneReq_.store(s, std::memory_order_release);
        return;
    }
    if (index == kSetList)
    {
        const int f = (int)std::lround(plain);
        if (f >= 1 && f <= 8) favReq_.store(f, std::memory_order_release);
    }
    if (index == kInitLayer) initLayer((int)std::lround(plain));
    // 1.73 SOUNDS page: a type or a page only browses, a sound changes the program.
    if (index < kSndType) return;
    if (index >= kExample) { exChanged(index, plain); return; }   // 1.76
    if (index == kDuoPair && plain >= 0.5f) { pairReq_.store((int)std::lround(plain), std::memory_order_release); requestDisplayUpdate(); }   // 1.75
    if (index > kSound) return;   // 1.74 DUO: read by the audio thread
    const int v = (int)std::lround(plain), type = clamp(getInt(kSndType), 0, nebsounds::kTypes - 1), n = sndN_[type];
    if (index == kSndType) soundView(type);
    else if (index == kSndPage) quiet(kSndPage, (float)clamp(v, 0, std::max(0, (n - 1) / nebsounds::kPerPage)));
    else if (v >= 1 && v <= n)
    {
        const int pr = sndProg_[type][v - 1];
        quiet(kSndPage, (float)((v - 1) / nebsounds::kPerPage));
        sndCur_.store(pr, std::memory_order_relaxed);
        if (top_->setSt_.load(std::memory_order_acquire) != 0) top_->setProg_.store(pr, std::memory_order_release);   // 1.77: SET AS BED is at work
        else sndReq_.store(pr + 1, std::memory_order_release);
    }
    else   // a turn past either end: back to the sound playing
    {
        const int pr = sndShown();
        quiet(kSound, (float)(sndType_[(size_t)pr] == type ? sndSlot_[(size_t)pr] : 0));
    }
    requestDisplayUpdate();
}

// 1.63 Init Layer: a tap on a MIXER pad (UI thread) puts one layer's settings back to their defaults, as
// if turned by hand (set(): the MPC shows the new values, a scene that played is left). What stays: the
// layer's switch and level (it keeps playing, or stays off), its source (Texture), its mute; then the pad
// row goes back to None (the next tap on the same pad acts again) and its text says what was reset.
inline void Nebula::initLayer(int k)
{
    if (k < 1 || k > 7) return;   // 1.67: + City
    int a = 0, b = 0;            // the range [a, b) to reset
    int keep0 = -1, keep1 = -1;  // kept inside it
    switch (k)
    {
        case 1: a = kWaterOn; b = kWaterOn + kNumWater; keep0 = kWaterOn; keep1 = kWaterLvl; break;
        case 2: a = kStarOn; b = kStarWidth + 1; keep0 = kStarOn; keep1 = kStarOn + 1; break;   // CONSTELL, Star Level
        case 3: a = kGrainMix; b = kGrainMix + kNumGrain; keep0 = kGrainMix; break;
        case 4: a = kStrMix; b = kStrMix + kNumStr; keep0 = kStrMix; break;
        case 5: a = kTexMix; b = kTexMix + kNumTex; keep0 = kTexMix; keep1 = kTexSlot; break;
        case 6: a = kCosFirst; b = kTailEnd; keep0 = kCosmosOn; keep1 = kCosLvl; break;
        default: a = kCityOn; b = kCityWidth + 1; keep0 = kCityOn; keep1 = kCityLvl; break;   // 1.67
    }
    for (int i = a; i < b; ++i)
        if (i != keep0 && i != keep1 && get(i) != param(i).def) set(i, param(i).def);
    initShown_.store(k, std::memory_order_relaxed);
    quiet(kInitLayer, 0.0f);
    requestDisplayUpdate();
}

// A sound parameter written by hand (knob, Q-Link, MUTATE): the sound is no longer the scene.
inline void Nebula::liveEdited(int index)
{
    if (!scnSet_[index] || getInt(kScene) == 0 || loadingState_.load(std::memory_order_acquire)) return;
    quiet(kScene, 0.0f);
    sceneShown_.store(0, std::memory_order_relaxed);
    dispReq_ = true;
}

// ---- MIDI (audio thread) -------------------------------------------------------------------------------
// Pad Notes: from the base note, 28 notes (MPK mini pads, base C1 = 36: bank A = scenes, bank B = set list):
//   +0..+7 scenes 1..8, +8..+15 favourites 1..8, +16..+20 mutes Water / Stars / Grain / Strings / Texture,
//   +21 Mute Cosmos (1.62; was reserved), +22 COLLAPSE, +23 MUTATE, +24 FADE OUT, +25 JOURNEY, +26 STORE, +27 HOLD.
// 1.67: Mute City has no pad note: the 28 notes are all in use, and a 29th (+28, E3 from the default base) would
// take a note people play.
// Note on = the action (toggles flip), note off = nothing. These notes do not play.
inline bool Nebula::livePad(const mpc::MidiEvent& ev)
{
    if (padBase_ < 0 || !(ev.isNoteOn() || ev.isNoteOff())) return false;
    const int k = (ev.note() & 0x7F) - padBase_;
    if (k < 0 || k >= 28) return false;
    if (!ev.isNoteOn()) return true;
    auto flip = [&](int i) { (isGlobal(i) ? top_ : this)->quiet(i, getBool(i) ? 0.0f : 1.0f); };
    if (k < 8)
    {
        if (getBool(kStore)) { storeScene(k); quiet(kStore, 0.0f); quiet(kScene, (float)(k + 1)); sceneShown_.store(k + 1, std::memory_order_relaxed); }
        else if (scnHas_[k].load(std::memory_order_acquire))
        {
            quiet(kScene, (float)(k + 1)); sceneShown_.store(k + 1, std::memory_order_relaxed);
            sceneReq_.store(k + 1, std::memory_order_release);
        }
    }
    else if (k < 16) { quiet(kSetList, (float)(k - 7)); favReq_.store(k - 7, std::memory_order_release); }
    else if (k < 21) flip(kMuteWater + (k - 16));
    else if (k == 21) flip(kMuteCosmos);   // 1.62 (was reserved)
    else if (k == 22) flip(kCollapse);
    else if (k == 23) mutReq_.store(true, std::memory_order_release);
    else if (k == 24) flip(kFadeOut);
    else if (k == 25) flip(kJourney);
    else if (k == 26) flip(kStore);
    else if (k == 27) flip(kHold);
    dispReq_ = true;
    return true;
}

// CC Map: eight knob CCs to Macro 1..4, XY X, XY Y, Horizon, Space. Soft takeover: a knob moves its
// parameter once it reaches (or crosses) the value the parameter has, so nothing jumps.
inline bool Nebula::liveCc(const mpc::MidiEvent& ev)
{
    if (ccBase_ < 0 || !ev.isController()) return false;
    const int k = ev.controller() - ccBase_;
    if (k < 0 || k >= 8) return false;
    static const int kDst[8] = {kMacro1, kMacro1 + 1, kMacro1 + 2, kMacro1 + 3, kXyX, kXyY, kHorizon, kSpace};
    const int i = kDst[k];
    const float v = (float)(ev.controllerValue() & 0x7F) * (1.0f / 127.0f);
    const float cur = getNormalised(i);
    if (!ccLive_[k] || std::fabs(cur - ccSent_[k]) > 1.5f / 127.0f)
    {   // not picked up (or moved by something else since): wait until the knob meets the value
        const float last = ccLast_[k];
        ccLive_[k] = std::fabs(v - cur) <= 1.5f / 127.0f || (last >= 0.0f && (last - cur) * (v - cur) <= 0.0f);
    }
    ccLast_[k] = v;
    if (!ccLive_[k]) return true;
    values_[(size_t)i]->store(v, std::memory_order_relaxed);
    ccSent_[k] = v;
    liveEdited(i);
    dispReq_ = true;
    return true;
}

// ---- Swell In (startVoice) -----------------------------------------------------------------------------
// A note that starts while no voice sounds opens a swell: every voice started until it ends fades in
// with it (its attack stretched to the swell's end, never shorter than Attack). FADE OUT running: none.
inline float Nebula::swellMs(bool newPhrase)
{
    const float sw = get(kSwellIn);
    if (sw <= 0.0f || top_->fdRun_) return 0.0f;
    const uint64_t now = blockClock_ + (uint64_t)std::max(0, evPos_);
    if (newPhrase)
    {
        bool any = false;
        for (const auto& v : voices_) any = any || v.env.isActive();
        if (!any) swEnd_ = now + (uint64_t)((double)sw * (double)sr_);
    }
    if (now >= swEnd_) return 0.0f;
    return (float)((double)(swEnd_ - now) * 1000.0 / (double)sr_);
}

// ---- output (per sample, after the master gain; only while FADE OUT or Safety runs) -----------------
inline void Nebula::liveOutSample(float& l, float& r)
{
    if (fdRun_)
    {
        fdU_ = clamp(fdU_ + fdRate_, 0.0f, 1.0f);
        const float a = 1.0f - fdU_, g = a * a * a;
        l *= g; r *= g;
    }
    if (safetyOn_)
    {
        const float x = std::max(std::fabs(l), std::fabs(r));
        sfEnv_ += (x > sfEnv_ ? sfEnvA_ : sfEnvR_) * (x - sfEnv_);
        sfRef_ += (sfEnv_ > sfRef_ ? sfRefUp_ : sfRefDn_) * (sfEnv_ - sfRef_);
        const float lim = std::max(2.0f * sfRef_, 0.25f);
        const float t = sfEnv_ > lim ? lim / sfEnv_ : 1.0f;
        sfG_ += (t < sfG_ ? sfGA_ : sfGR_) * (t - sfG_);
        l *= sfG_; r *= sfG_;
    }
}

// After the block: the fade's end (silence: the held notes let go) / its way back.
inline void Nebula::liveOutEnd()
{
    if (safetyOn_) sfSnap_.store((int)std::lround(-20.0f * std::log10(std::max(sfG_, 1.0e-4f))), std::memory_order_relaxed);
    if (!fdRun_) return;
    if (fadeLast_ && fdU_ >= 1.0f && !fdDone_) { fdDone_ = true; Nebula& s = soloE(); s.releaseHeld(); s.publishHeld(); dispReq_ = true; }
    if (!fadeLast_ && fdU_ <= 0.0f) { fdRun_ = false; liveOut_ = safetyOn_; dispReq_ = true; }
}

// ---- value texts (UI thread) ---------------------------------------------------------------------------
inline bool Nebula::liveText(int index, float plain, std::string& out)
{
    char b[32];
    auto secs = [&](float s) {
        if (s < 9.95f) std::snprintf(b, sizeof b, "%.1f s", s);
        else if (s < 100.0f) std::snprintf(b, sizeof b, "%.0f s", s);
        else std::snprintf(b, sizeof b, "%d:%02d", (int)s / 60, (int)s % 60);
        return std::string(b);
    };
    auto clockTxt = [&](int s) { std::snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60); return std::string(b); };
    const int iv = (int)std::lround(plain);
    switch (index)
    {
        case kScene:
        {
            if (iv < 1) { out = "None"; return true; }
            const int st = sceneSnap_.load(std::memory_order_relaxed);
            if (st >= 2000) { out = "Scene " + std::to_string(iv) + " bar"; return true; }
            if (st >= 1000) { out = "To " + std::to_string(iv) + " " + std::to_string(st - 1000) + "%"; return true; }
            out = "Scene " + std::to_string(iv);
            return true;
        }
        case kStore: out = plain >= 0.5f ? "On" : "Off"; return true;   // Off / On: a pad (the scene pads say "STORE + tap")
        case kSceneGlide: out = plain <= 0.0f ? "Jump" : secs(plain); return true;
        case kJourney:
        {
            const int st = jState_.load(std::memory_order_relaxed);
            if (st == 2) { out = "Need 2 scenes"; return true; }
            if (plain < 0.5f) { out = st == 3 ? "Done" : "Off"; return true; }
            if (st != 1) { out = "On"; return true; }   // not started yet (the audio thread starts it)
            const int leg = jLeg_.load(std::memory_order_relaxed), s = jSecs_.load(std::memory_order_relaxed);
            if (leg >= 100) out = "To " + std::to_string(leg - 100 + 1) + " " + clockTxt(s);
            else out = std::to_string(leg / 10 + 1) + ">" + std::to_string(leg % 10 + 1) + " " + clockTxt(s);
            return true;
        }
        case kJrnyLoop: out = plain >= 0.5f ? "Loop" : "Once"; return true;
        case kLeg1Time: case kLeg2Time: case kLeg3Time: case kLeg4Time:
            std::snprintf(b, sizeof b, plain < 9.95f ? "%.1f min" : "%.0f min", plain); out = b; return true;
        case kMuteWater: case kMuteStars: case kMuteGrain: case kMuteStr: case kMuteTex: case kMuteCosmos: case kMuteCity:
        {   // a pad: "Mute Water On"; 1.63: while its fade runs, which way ("Fading" / "Back in")
            const int k = index == kMuteCosmos ? 5 : (index == kMuteCity ? 6 : index - kMuteWater);
            const bool fading = (muteSnap_.load(std::memory_order_relaxed) >> k) & 1;
            out = fading ? (plain >= 0.5f ? "Fading" : "Back in") : (plain >= 0.5f ? "On" : "Off");
            return true;
        }
        case kInitLayer:
        {   // 1.63: the pads say what the last tap reset ("Water reset"), else what they do
            static const char* const kName[8] = {"", "Water", "Stars", "Grain", "Strings", "Texture", "Cosmos", "City"};
            const int k = initShown_.load(std::memory_order_relaxed);
            if (iv >= 1 && iv <= 7) out = kName[iv];
            else out = k >= 1 && k <= 7 ? std::string(kName[k]) + " reset" : std::string("Tap a layer");
            return true;
        }
        case kMuteFade: out = secs(plain); return true;
        case kSwellIn: out = plain <= 0.0f ? "Off" : "Swell " + secs(plain); return true;
        case kFadeOut:
        {
            const int f = fadeSnap_.load(std::memory_order_relaxed);
            if (f == -1 && plain >= 0.5f) out = "Silent";
            else if (f > 0 && f < 10000 && plain >= 0.5f) out = "Fading " + clockTxt(f);
            else if (f >= 10000 && plain < 0.5f) out = "Back " + clockTxt(f - 10000);
            else out = plain >= 0.5f ? "On" : "Off";
            return true;
        }
        case kFadeTime: out = secs(plain); return true;
        case kSafety:
        {
            if (plain < 0.5f) { out = "Off"; return true; }
            const int db = sfSnap_.load(std::memory_order_relaxed);
            out = db >= 1 ? "Caught -" + std::to_string(db) + " dB" : "On";
            return true;
        }
        case kSeamless: out = plain <= 0.0f ? "Off" : "Glide " + secs(plain); return true;
        case kSetList:
        {
            if (iv < 1 || iv > 8) { out = "None"; return true; }
            const int pr = getInt(kFav1 + iv - 1);
            std::string nm = pr >= 0 && pr < (int)progNames_.size() ? progNames_[(size_t)pr] : std::string("?");
            if (nm.size() > 4 && nm[3] == ' ') nm = nm.substr(4);   // "DRM Velvet Sky" -> "Velvet Sky"
            out = std::to_string(iv) + " " + nm;
            return true;
        }
        case kSound:
        {   // 1.73: the sound playing, whatever the page lists; "Next:" while it waits for the bar line
            const int pr = sndShown();
            out = (barSnap_.load(std::memory_order_relaxed) & 4) != 0 ? "Next: " : "";
            out += pr >= 0 && pr < (int)sndLabel_.size() && sndLabel_[(size_t)pr][0] ? std::string(sndLabel_[(size_t)pr]) : progNames_[(size_t)pr];
            return true;
        }
        // 1.74 DUO
        case kDuo:
        {
            const int st = bedSt_.load(std::memory_order_relaxed);
            out = plain < 0.5f ? "Off" : st == 3 ? "No RAM" : st == 1 ? "Loading" : "On";
            return true;
        }
        case kDuoChords:
        {
            static const char* const kT[4] = {"Left: low keys", "Pads: 8 notes", "Auto: in bars", "Pads: 8 notes"};   // 1.77: Follow rests
            out = kT[clamp(iv, 0, 3)];
            return true;
        }
        // 1.77
        case kBedFrom:
        {
            static const char* const kT[4] = {"Played: yours", "Left: low keys", "Pads: 8 notes", "Auto: in bars"};
            out = kT[clamp(iv, 0, 3)];
            return true;
        }
        case kSetBed:
        {
            static const char* const kT[6] = {"Hold + tap", "Hold a chord", "This is the BED", "BED is set", "Wait...", "No RAM"};
            out = kT[clamp(msg_.load(std::memory_order_relaxed), 0, 5)];
            return true;
        }
        case kEdit: out = plain >= 0.5f ? "BED" : "SOLO"; return true;
        case kNewChord: out = plain >= 0.5f ? "Play a chord" : "Tap + play"; return true;
        case kDuoPair:
            out = (barSnap_.load(std::memory_order_relaxed) & 8) && iv > 0 && iv == getInt(kDuoPair) ? "Next bar" : "";
            return !out.empty();
        case kDuoSplit:
        {
            static const char* const kN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            out = std::string(kN[iv % 12]) + std::to_string(iv / 12 - 2) + " up: solo";
            return true;
        }
        case kBedChord:
            if (iv < 1) out = "Off";
            else if (!getBool(kDuo)) return false;
            else out = chordName(clamp(iv, 1, 8));
            return true;
        case kBedGlide: out = secs(plain * 0.001f); return true;
        case kDrama:
            std::snprintf(b, sizeof b, "%s %.0f%%", plain < 20.0f ? "Buried" : plain < 45.0f ? "Dark" : plain <= 55.0f ? "Natural" : plain < 80.0f ? "Open" : "Epic", plain);
            out = b;
            return true;
        case kMakeRoom:
            if (plain < 0.5f) { out = "Off"; return true; }
            std::snprintf(b, sizeof b, "%s -%.0f dB", plain < 35.0f ? "Soft" : plain < 70.0f ? "Back" : "Far", plain * 0.1f);
            out = b;
            return true;
        case kBedVol:
            std::snprintf(b, sizeof b, "%.1f dB", plain);
            out = b;
            return true;
        case kBedOct: out = iv < 0 ? "Low" : iv > 0 ? "High" : "Normal"; return true;
        case kBedProg:
        {
            const int pr = clamp(iv, 0, (int)progNames_.size() - 1);
            out = sndLabel_[(size_t)pr][0] ? std::string(sndLabel_[(size_t)pr]) : progNames_[(size_t)pr];
            return true;
        }
        default: return false;   // choices: their names
    }
}
