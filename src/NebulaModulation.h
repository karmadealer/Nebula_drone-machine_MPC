// Nebula - evolution engine, movement (LFOs, Gravity, Flyby), Constellation stars, harmony.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. Moved verbatim in 1.12.4 (Phase 12).
#pragma once

// ---- evolution engine (lane math in NebulaEvolve.h) ---------------------------
// Edge-triggered CAPTURE / RECALL / RE-EVOLVE (every press acts) and the recall status.
inline void Nebula::handleEvoControls()
{
    const bool c = snap_.buttons.capture, r = snap_.buttons.recall, e = snap_.buttons.reEvolve;
    if (c != lastCapBtn_) { lastCapBtn_ = c; captureReq_ = true; }
    if (r != lastRecBtn_) { lastRecBtn_ = r; recallReq_ = true; }
    if (e != lastReEvoBtn_) { lastReEvoBtn_ = e; reEvolveReq_ = true; }
    const bool f = snap_.buttons.fly;
    if (f != lastFlyBtn_) { lastFlyBtn_ = f; if (flySrc_ != 1) flyReq_ = true; }
    curHash_ = soundHashCached();
    const int status = !capValid_ ? 0 : (curHash_ == capHash_ ? 1 : 2);
    statusSnap_.store(status, std::memory_order_relaxed);
    // 1.23: MUT BACK / FWD value texts (Mutator::latchTexts()).
    mut_.latchTexts();
}

// Hash of everything that shapes the sound (parameters except performance switches,
// plus the held notes): equal hash at recall time = fully reproducible.
inline uint32_t Nebula::soundHash() const
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < kNumParams; ++i)
    {
        if (isLive(i)) continue;   // 1.60 live performance controls: never the sound (1.61: the rhythm after them is)
        if (i == kHold || i == kReleaseBtn || i == kHoldMode || i == kEvoFreeze
            || i == kCapture || i == kRecall || i == kReEvolve
            || i == kFlyBtn || i == kFlySrc || i == kFlyNote) continue;
        if (i == kLoopOn || i == kLoopRec) continue;   // 1.40: performance (the take is not captured)
        if (i == kCpuGuard) continue;                  // 1.49: a CPU setting, not the sound
        if (i == kCollapse) continue;                  // 1.53: a performance button (its state is not captured)
        // 1.7 Express routes act only on live pressure / wheel (never captured): performance.
        if (i >= kPrsDst1 && i <= kPrsCurve) continue;
        // 1.11 Mutate controls do not shape the sound (their results are ordinary parameters).
        if (i >= kMutate && i < kLfo1Sync) continue;
        if (i == kMutBack || i == kMutFwd) continue;   // 1.23 MUTATE history buttons
        if (i >= kLockOsc && i <= kLockMod) continue;  // 1.24 MUTATE locks (settings, not sound)
        // 1.13 tempo sync: a Div counts only while its Sync is on (the rule below skips defaults).
        if (i > kLfo1Sync && i <= kOrbDiv && ((i - kLfo1Sync) & 1) && !getBool(i - 1)) continue;
        // 1.14 Morph: the target counts only while Morph is above 0 (Morph itself: rule below).
        if (i == kMorphTgt && get(kMorph) == 0.0f) continue;
        // 1.8 Rev Mode / Shim Interval: count only when not at default (old captures stay Exact).
        if (i >= kRevMode && get(i) == param(i).def) continue;
        // Phase 3 parameters count only when used, so captures made before them stay Exact.
        if (i >= kDroneVox && i < kLfo1Shape && get(i) == param(i).def) continue;
        // Phase 5 parameters: "at default" with a tolerance, because a log parameter reset to
        // its default (old projects) does not round-trip bit-exactly through normalised.
        if (i >= kLfo1Shape && std::fabs(get(i) - param(i).def) <= 1.0e-4f * std::max(1.0f, std::fabs(param(i).def))) continue;
        float v = getNormalised(i);
        // 1.19: the destination lists grew (11 -> 18 choices), which moved every destination's
        // normalised value; hash the 1.18 normalisation (index / 10) so captures stay Exact.
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 1)
            v = (float)getInt(i) / (float)(Move::kLegacyDest - 1);
        // 1.53: the destination lists grew (26 -> 27, Horizon): the macro destinations hash their 1.52
        // normalisation (index / 25), so captures of projects with macro routes stay Exact.
        if (i >= kMac1DstA && i <= kMacLast && ((i - kMac1DstA) & 1) == 0)
            v = (float)getInt(i) / (float)(Move::kDest152 - 1);
        // 1.66: Rev Mode grew (Classic / Lush + Vast): hash the 1.65 normalisation (index / 1), so captures stay Exact.
        if (i == kRevMode) v = (float)getInt(i);
        // 1.37: the source lists grew (8 -> 12): hash the 1.36 normalisation (index / 7).
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 0)
            v = (float)getInt(i) / (float)(Move::kLegacySources - 1);
        uint32_t b; std::memcpy(&b, &v, 4);
        h = (h ^ b) * 16777619u;
    }
    int notes[kMaxHeld], c = 0;
    for (const auto& v : voices_)
        if (v.held && v.env.isActive() && c < kMaxHeld) notes[c++] = v.note;
    for (int i = 1; i < c; ++i)
        for (int j = i; j > 0 && notes[j - 1] > notes[j]; --j) std::swap(notes[j - 1], notes[j]);
    for (int i = 0; i < c; ++i) h = (h ^ (uint32_t)(notes[i] + 1)) * 16777619u;
    return h;
}

// 1.20.1 (Phase 29, CPU): soundHash() is a pure function of the normalised parameter values and
// the held notes, but costs ~180 plain-value conversions (pow for log parameters) per block. Reuse
// the last hash while none of its inputs changed (same bits). Audio thread only (handleEvoControls).
inline uint32_t Nebula::soundHashCached()
{
    bool same = hashValid_;
    for (int i = 0; i < kNumParams; ++i)
    {
        const float v = getNormalised(i);
        uint32_t b; std::memcpy(&b, &v, 4);
        if (b != hashNorm_[i]) { hashNorm_[i] = b; same = false; }
    }
    int notes[kMaxHeld], c = 0;
    for (const auto& v : voices_)
        if (v.held && v.env.isActive() && c < kMaxHeld) notes[c++] = v.note;
    if (c != hashNoteN_) { hashNoteN_ = c; same = false; }
    for (int i = 0; i < c; ++i) if (notes[i] != hashNotes_[i]) { hashNotes_[i] = notes[i]; same = false; }
    if (!same) { hashVal_ = soundHash(); hashValid_ = true; }
    return hashVal_;
}

inline float Nebula::wowValue(float wow, float wowPh, float flPh)
{
    return wow * (14.0f * fastSin01(wowPh) + 2.5f * fastSin01(flPh));
}

// One evolution step on the 32-sample grid. advance = false only in reset().
inline void Nebula::evolveTick(bool advance)
{
    bool jump = forceGlide_;
    forceGlide_ = false;
    if (advance)
    {
        if (captureReq_)
        {
            captureReq_ = false;
            cap_ = evo_; capHash_ = curHash_; capValid_ = true;
            statusSnap_.store(1, std::memory_order_relaxed);
        }
        if (recallReq_)
        {
            recallReq_ = false;
            if (capValid_)
            {
                // Phases jump to the captured ones; offsets keep the outputs continuous.
                lfoOff_ += fastSin01(evo_.filtPh) - fastSin01(cap_.filtPh);
                wowOff_ += wowValue(wow_, evo_.wowPh, evo_.flPh) - wowValue(wow_, cap_.wowPh, cap_.flPh);
                evo_ = cap_;
                jump = true;
            }
        }
        if (reEvolveReq_)
        {
            reEvolveReq_ = false;
            ++evo_.gen;
            evo_.varSeed = EvoLanes::nextSeed(evo_.varSeed, evo_.gen);
            jump = true;
        }
        if (!evoFreeze_)
        {
            if (orbitActive_)
            {
                const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
                const double cyc = ppq / (beatsPerBar_ * (double)orbitBars_);
                evo_.t = (cyc - std::floor(cyc)) * (double)orbitK_;
            }
            else evo_.t += evoStep_;
        }
        if (orbitActive_)
        {
            // Orbit: the filter LFO phase also follows the song position within the orbit.
            const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
            const double len = beatsPerBar_ * (double)orbitBars_;
            const double sec = (ppq - std::floor(ppq / len) * len) / (ppqPerSample_ * (double)sr_);
            const double cyc = sec * (double)lfoInc_ * (double)sr_ / (double)kChunk;
            const float ph = (float)(cyc - std::floor(cyc));
            float expect = evo_.filtPh + lfoInc_; if (expect >= 1.0f) expect -= 1.0f;
            float dph = std::fabs(ph - expect); if (dph > 0.5f) dph = 1.0f - dph;
            if (dph > 1.0e-3f) lfoOff_ += fastSin01(evo_.filtPh) - fastSin01(ph);   // locate / wrap: glide
            evo_.filtPh = ph < 1.0f ? ph : 0.0f;
        }
        else { evo_.filtPh += lfoInc_; if (evo_.filtPh >= 1.0f) evo_.filtPh -= 1.0f; }
        float wi = 0.55f * (float)kChunk / sr_, fi = 6.3f * (float)kChunk / sr_;
        if (bhOn_) { wi *= bhTf_; fi *= bhTf_; }   // 1.53 Black Hole time dilation
        evo_.wowPh += wi; if (evo_.wowPh >= 1.0f) evo_.wowPh -= 1.0f;
        evo_.flPh += fi; if (evo_.flPh >= 1.0f) evo_.flPh -= 1.0f;
        lfoOff_ *= glideDecay_; if (std::fabs(lfoOff_) < 1.0e-6f) lfoOff_ = 0.0f;
        wowOff_ *= glideDecay_; if (std::fabs(wowOff_) < 1.0e-5f) wowOff_ = 0.0f;
    }
    const int K = orbitActive_ ? orbitK_ : 0;
    if (K != lastK_) { jump = true; lastK_ = K; }
    lanes_.varSeed = evo_.varSeed; lanes_.gen = evo_.gen;
    for (int l = 0; l < kLanes; ++l)
    {
        const float raw = lanes_.raw(l, evo_.t, K);
        if (!lanesInit_) prevRaw_[l] = raw;
        float g = glide_[l] * glideDecay_;
        const float d = raw - prevRaw_[l];
        // Natural motion is < 0.003 per tick; anything bigger is a jump: glide over it.
        if (jump || std::fabs(d) > 0.006f) g -= d;
        if (std::fabs(g) < 1.0e-6f) g = 0.0f;
        glide_[l] = g;
        prevRaw_[l] = raw;
        lane_[l] = clamp(raw + g, -1.0f, 1.0f);
    }
    lanesInit_ = true;

    // Targets that follow the lanes (smoothed again at chunk rate in controlTick).
    const float dep = depth_, harm = depth_ * (1.0f - stab_), mov = depth_ * movement_;
    cutLogT_ = clamp(cutLogBase_ + lane_[0] * 1.25f * dep, 4.9f, 14.2f);
    pos1T_ = wave1_ + clamp(morph1_ + lane_[1] * 0.6f * dep, 0.0f, 1.0f);
    pos2T_ = wave2_ + clamp(morph2_ + lane_[2] * 0.6f * dep, 0.0f, 1.0f);
    cents1T_ = cents1Base_;
    cents2T_ = cents2Base_ + lane_[5] * 9.0f * harm;
    noiseT_ = noiseBase_ * clamp(1.0f + 0.6f * lane_[7] * mov, 0.0f, 2.0f);
}

// ---- movement (shape math in NebulaMove.h) --------------------------------------------
// Mod matrix, Gravity and Flyby on the 32-sample grid. advance = false only in reset(): the
// destinations are computed from the current phases and the slews snap to them.
// Runs before evolveTick(), which clears the CAPTURE / RECALL requests and forceGlide_.
inline void Nebula::modTick(bool advance)
{
    bool jump = forceGlide_;                      // state load
    if (exGlide_.load(std::memory_order_relaxed)) { exGlide_.store(false, std::memory_order_relaxed); jump = true; }   // 1.76: an example on / off
    if (advance)
    {
        if (captureReq_) { modCap_ = mod_; srcCap_ = getSrc(); srcCapValid_ = true; }   // 1.44: + the sources
        if (recallReq_ && (capValid_ || captureReq_))
        {
            mod_ = modCap_; jump = true;
            if (srcCapValid_) setSrc(srcCap_);   // 1.44: Chaos / Walk / Vox LFO replay from the moment
        }
        for (int i = 0; i < Move::kLfos; ++i)
        {
            if (lfoSync_[i] && starSong_ && ppqPerSample_ > 0.0)
            {
                // 1.13 tempo sync, transport playing: the phase (in cycles) is the song position
                // over the division, so the same bar gives the same LFO value whatever the block
                // size. Start / locate / loop jump: glide like a recall (tempo changes do not).
                const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
                const double ph = ppq / lfoBeats_[i];
                if (std::fabs(ph - (mod_.lfo[i] + modInc_[i])) > 0.01) jump = true;
                mod_.lfo[i] = ph;
                continue;
            }
            mod_.lfo[i] += modInc_[i];
            if (mod_.lfo[i] >= 1.0e9) mod_.lfo[i] -= 1.0e9;
        }
        mod_.grav += gravInc_;
        if (mod_.grav >= 1.0e9) mod_.grav -= 1.0e9;
        flyTick();
        sourceTick();   // 1.37: Chaos / Walk / Follow / Vox LFO (only those a route uses)
    }

    float src[Move::kSources];
    src[0] = 0.0f;
    for (int i = 0; i < Move::kLfos; ++i) src[1 + i] = Move::lfo(i, modShape_[i], mod_.lfo[i], modEdge_[i]);
    Move::gravity(mod_.grav, src + 1 + Move::kLfos);
    // 1.37 sources: Chaos and Walk bipolar, Follow unipolar 0..1, Vox LFO bipolar (the global phase:
    // a route to Pitch takes each voice's own phase instead, see updateVoiceControl()).
    src[Move::kSrcChaos] = chaosOn_ ? Sources::chaosValue(lzX_) : 0.0f;
    src[Move::kSrcWalk] = walkS_;
    src[Move::kSrcFollow] = follow_;
    src[Move::kSrcVlfo] = vlfoOn_ ? vlfoValue(vlfoPh_) : 0.0f;
    // 1.57 XY pad: unipolar 0..1, ~80 ms glide on the control grid (snapped on reset / load). At rest
    // both are exactly 0, so a route from them adds 0.
    for (int k = 0; k < 2; ++k)
    {
        float c = advance ? xyCur_[k] + xyCoef_ * (xyT_[k] - xyCur_[k]) : xyT_[k];
        if (std::fabs(xyT_[k] - c) < 1.0e-5f) c = xyT_[k];
        xyCur_[k] = c;
    }
    src[Move::kSrcXyX] = xyCur_[0];
    src[Move::kSrcXyY] = xyCur_[1];
    src[Move::kSrcSteps] = seqVal_;   // 1.61: the 16-step sequence, unipolar 0..1 (rhythmTick(); 0 while unused)
    // 1.64 Tide: one slow sine per Tide Time (free) or per Tide Bars of the song position while the MPC plays
    // (like a synced LFO: the same bar gives the same value). 0 while no route uses it (and it starts from 0).
    if (tideOn_)
    {
        if (advance)
        {
            if (tideSync_ && starSong_ && ppqPerSample_ > 0.0)
            {
                const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
                tidePh_ = ppq / tideBeats_;
            }
            else tidePh_ += tideInc_;
            if (tidePh_ >= 1.0e9) tidePh_ -= 1.0e9;
        }
        const double f = tidePh_ - std::floor(tidePh_);
        tideVal_ = Stars::sine((float)f);
    }
    src[Move::kSrcTide] = tideVal_;
    float raw[kModN] = {};
    for (int s = 0; s < Move::kSlots; ++s)
        if (slotSrc_[s] != 0 && slotDst_[s] != 0 && slotAmt_[s] != 0.0f
            && !(slotSrc_[s] == Move::kSrcVlfo && slotDst_[s] == Move::kPitch))
            raw[slotDst_[s]] += src[slotSrc_[s]] * slotAmt_[s];
    // Express (1.7): live pressure / wheel, smoothed (Press Glide). Unipolar 0..1 sources.
    if (advance)
    {
        prsCur_ += exCoef_ * (pressureTarget() - prsCur_);
        whlCur_ += exCoef_ * (wheelT_ - whlCur_);
        if (prsCur_ < 1.0e-6f) prsCur_ = 0.0f;
        if (whlCur_ < 1.0e-6f) whlCur_ = 0.0f;
    }
    float power = 0.0f;
    for (int r = 0; r < 4; ++r)
    {
        const float v = r < 2 ? prsCur_ : whlCur_;
        if (exDst_[r] != 0 && exAmt_[r] != 0.0f && v != 0.0f) raw[exDst_[r]] += v * exAmt_[r];
        if (exPow_[r] != 0.0f && v != 0.0f) power += v * exPow_[r];   // 1.65 POWER
    }
    // 1.65 POWER: one gesture for the brass swell. At 100 %: cutoff +1.5 octaves, detune x1.7, level +1.9 dB (the
    // bus gain), and through readParams() Tape Drive +30 and Ensemble mix +35 (per block). Negative depth = the other
    // way. Through the usual route slew; 0 (no route, no pressure) adds nothing.
    // 1.68: + the mod slots and macros routed to POWER (their slewed sum from the last tick, one chunk late).
    if (modCur_[Move::kPower] != 0.0f) power += modCur_[Move::kPower];
    power = clamp(power, -1.0f, 1.5f);
    powerCur_ = power;
    if (power != 0.0f)
    {
        raw[Move::kCutoff] += 0.5f * power;
        raw[Move::kDetune] += 0.5f * power;
        raw[kModGain] += 0.25f * power;
    }
    // 1.38 macros: knob x depth into each route's destination (slewed below like every route).
    if (macroOn_)
        for (int m = 0; m < 4; ++m)
            if (macroVal_[m] != 0.0f)
                for (int r = 0; r < 3; ++r)
                    if (macroAmt_[m][r] != 0.0f) raw[macroDst_[m][r]] += macroVal_[m] * macroAmt_[m][r];
    if (gravity_ > 0.0f)
    {
        // Built-in Gravity routing: planet 1 -> cutoff + detune, 2 -> pan + width,
        // 3 (slowest) -> reverb send + shimmer.
        const float* g = src + 1 + Move::kLfos;
        raw[Move::kCutoff] += g[0] * 0.25f * gravity_;
        raw[Move::kDetune] += g[0] * 0.2f * gravity_;
        raw[Move::kPan] += g[1] * 0.35f * gravity_;
        raw[Move::kWidth] += g[1] * 0.25f * gravity_;
        raw[Move::kRevSend] += g[2] * 0.3f * gravity_;
        raw[Move::kShimmer] += g[2] * 0.3f * gravity_;
    }
    if (under_) bedMod(raw);   // 1.74: Drama, a new chord's bloom, Make Room
    // Flyby (a cut pass glides out through flyOff_).
    raw[Move::kPitch] += (fly_.cents + flyOff_[0]) * (1.0f / 200.0f);
    raw[Move::kPan] += fly_.pan + flyOff_[1];
    raw[kModGain] += fly_.swell + flyOff_[2];
    raw[Move::kRevSend] += (fly_.rev + flyOff_[3]) * 2.0f;

    // Recall / state load: glide over the phase jump (~1.5 s); then a ~10 ms slew.
    for (int k = 1; k < kModN; ++k)
    {
        float o = modOff_[k] * glideDecay_;
        if (jump && modInit_) o += modPrev_[k] - raw[k];
        if (std::fabs(o) < 1.0e-6f) o = 0.0f;
        modOff_[k] = o;
        modPrev_[k] = raw[k];
        const float t = raw[k] + o;
        const float sl = k == Move::kCutoff ? modSlewCut_ : modSlew_;
        float c = advance ? modCur_[k] + sl * (t - modCur_[k]) : t;
        if (std::fabs(t - c) < 1.0e-6f) c = t;
        modCur_[k] = c;
    }
    modInit_ = true;

    modCents_ = clamp(modCur_[Move::kPitch] * 200.0f, -1200.0f, 1200.0f);
    modDetMul_ = modCur_[Move::kDetune] != 0.0f ? std::exp2(clamp(modCur_[Move::kDetune] * 1.5f, -3.0f, 3.0f)) : 1.0f;
    // Cutoff: also rate-limited (0.05 oct per 32 samples, 6 oct in ~0.1 s), because the voice
    // filters are retuned once per 32-sample chunk and big steps there would click.
    const float cutT = clamp(modCur_[Move::kCutoff] * 3.0f, -6.0f, 6.0f);
    modCut_ = advance ? clamp(cutT, modCut_ - 0.05f, modCut_ + 0.05f) : cutT;
    modReso_ = modCur_[Move::kReso] * 0.5f;
    busPan0_ = busPan1_; busWid0_ = busWid1_; busGain0_ = busGain1_;
    busPan1_ = clamp(modCur_[Move::kPan], -1.0f, 1.0f);
    // 1.45 Binaural front / back: how far behind the head the drone is. Gravity's planet 2 (the pan
    // planet) is behind on the half of its orbit where its quarter-turn axis is negative; a Flyby
    // recedes behind after its closest point. Pan routes stay in front (they carry no depth). Slewed
    // ~50 ms; only while Binaural is On (else it rests at 0).
    if (binOn_)
    {
        float rear = fly_.rear;
        if (gravity_ > 0.0f)
        {
            const float c = Move::planetCos(mod_.grav / Move::kRatio2, 0.31f);
            if (c < 0.0f) rear -= c * gravity_;
        }
        rear = clamp(rear, 0.0f, 1.0f);
        rearCur_ = advance ? rearCur_ + rearSlew_ * (rear - rearCur_) : rear;
        if (std::fabs(rear - rearCur_) < 1.0e-5f) rearCur_ = rear;
    }
    else rearCur_ = 0.0f;
    busWid1_ = clamp(1.0f + modCur_[Move::kWidth], 0.0f, 2.0f);
    busGain1_ = clamp(1.0f + modCur_[kModGain], 0.1f, 2.0f);
    if (!advance) { busPan0_ = busPan1_; busWid0_ = busWid1_; busGain0_ = busGain1_; }
}

// 1.37 mod sources, once per 32-sample chunk (before the matrix sums them). Each runs only while
// a route uses it (nothing per sample, nothing at all when unused):
//   Chaos  = the x of a Lorenz attractor (sigma 10, rho 28, beta 8/3; Heun steps, Chaos Rate = time
//            scale): smooth, never repeating, bounded (|x| < 20 -> /19, clamped).
//   Walk   = a random walk reflected at +-1 (steps from a hash of a counter, Walk Rate = speed),
//            smoothed by a one-pole at the same rate: wandering, never jumping.
//   Follow = the synth bus level (drone + layers, before the FX), mean square per chunk -> dB ->
//            0..1 (Follow Gain 50 %: -60 dBFS = 0, -12 dBFS = 1), attack Follow Time / 4, release
//            Follow Time.
//   Vox LFO = a sine / triangle at VLFO Rate; voices take it at their own phase (note x golden
//            ratio) for Pitch, the other destinations get the global phase.
inline void Nebula::sourceTick()
{
    // 1.44: the Chaos / Walk maths live in NebulaSources.h (shared with Nebula FX; same arithmetic).
    if (chaosOn_) Sources::lorenz(lzX_, lzY_, lzZ_, chaosDt_, 2);
    if (walkOn_) Sources::walk(walk_, walkS_, walkN_, walkStep_, walkCoef_);
    if (followOn_)
    {
        const float ms = followAcc_ * (1.0f / (2.0f * (float)kChunk));
        followAcc_ = 0.0f;
        const float db = 10.0f * std::log10(ms + 1.0e-12f);
        const float t = clamp((db + 60.0f + followShift_) * (1.0f / 48.0f), 0.0f, 1.0f);
        follow_ += (t > follow_ ? followAtk_ : followRel_) * (t - follow_);
        if (follow_ < 1.0e-6f) follow_ = 0.0f;
    }
    if (vlfoOn_)
    {
        vlfoPh_ += vlfoInc_;
        if (vlfoPh_ >= 1.0e6) vlfoPh_ -= 1.0e6;
    }
    vlfoPitch_ += modSlew_ * (vlfoPitchT_ - vlfoPitch_);
    if (std::fabs(vlfoPitchT_ - vlfoPitch_) < 1.0e-6f) vlfoPitch_ = vlfoPitchT_;
}

// Flyby pass: progress on the 32-sample grid; settings are taken at the trigger.
inline void Nebula::flyTick()
{
    for (auto& o : flyOff_) { o *= flyDecay_; if (std::fabs(o) < 1.0e-6f) o = 0.0f; }
    if (flyReq_)
    {
        flyReq_ = false;
        if (flyOn_)
        {
            flyOff_[0] += fly_.cents; flyOff_[1] += fly_.pan;
            flyOff_[2] += fly_.swell; flyOff_[3] += fly_.rev;
        }
        const float sp = clamp(pv(kFlySpeed) * 0.01f, 0.0f, 1.0f);
        const float di = clamp(pv(kFlyDist) * 0.01f, 0.0f, 1.0f);
        const float dur = 30.0f * std::pow(0.1f, sp);           // 30 s .. 3 s
        flyInc_ = (float)kChunk / (dur * sr_);
        flyP_ = 0.0f;
        flyOn_ = true;
        flyD_ = 0.12f + 0.88f * di;
        flyDist01_ = di;
        flyBeta_ = 0.025f + 0.1f * sp;                         // up to ~2 semitones
        switch (clamp(getInt(kFlyDir), 0, 3))
        {
            case 0: flyDir_ = 1.0f; break;
            case 1: flyDir_ = -1.0f; break;
            case 2: flyDir_ = (flyCount_ & 1u) ? -1.0f : 1.0f; break;
            default: flyDir_ = (EvoLanes::mix32(flyCount_ * 0x9E3779B9u + 0x464C59u) & 1u) ? -1.0f : 1.0f; break;
        }
        ++flyCount_;
    }
    if (flyOn_)
    {
        flyP_ += flyInc_;
        if (flyP_ >= 1.0f) { flyOn_ = false; flyP_ = 0.0f; }
    }
    fly_ = flyOn_ ? Move::flyby(flyP_, flyD_, flyBeta_, flyDir_, flyDist01_) : Move::Fly();
}

// ---- Constellation (voice and step math in NebulaStars.h) ------------------------------
// Step clock and star triggers on the 32-sample grid. Runs before evolveTick(), which
// clears the CAPTURE / RECALL requests. Touches no audio and no shared state, so with
// CONSTELL off and no star ringing the output is exactly that of Phase 5.
inline void Nebula::starTick()
{
    if (captureReq_) starCap_ = star_;
    if (recallReq_ && (capValid_ || captureReq_))
    {
        star_ = starCap_;
        starLast_ = (int64_t)std::floor(star_.pos);   // the recalled step has already played
    }
    const double stepSmp = std::max(starSec_ * (double)sr_, (double)kChunk);
    const int src = (orbitActive_ || (starSync_ && starSong_)) && ppqPerSample_ > 0.0 ? (orbitActive_ ? 2 : 1) : 0;
    if (src != 0)
    {
        // From the song position: the same bar (or orbit position) plays the same stars.
        // The tiny offset keeps a step boundary that falls exactly on a 32-sample tick on
        // the same side whatever the host's block size (the position is summed per block).
        const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
        if (src == 2)
        {
            const double len = beatsPerBar_ * (double)orbitBars_;
            const double in = ppq - std::floor(ppq / len) * len;
            star_.pos = (starSync_ ? in / starBeats_ : in / (ppqPerSample_ * stepSmp)) + 1.0e-7;
        }
        else star_.pos = ppq / starBeats_ + 1.0e-7;
    }
    else
    {
        star_.pos += (double)kChunk / stepSmp;
        if (star_.pos >= 1.0e11) star_.pos -= 1.0e11;
    }
    const int64_t k = (int64_t)std::floor(star_.pos);
    if (src != starSrc_)
    {
        // The clock now follows the song (play pressed, Orbit on): a step that has just
        // begun (play from a bar start) still plays; one already under way waits.
        if (src != 0)
        {
            const double chunkSteps = src == 2 && !starSync_ ? (double)kChunk / stepSmp
                                                             : (double)kChunk * ppqPerSample_ / starBeats_;
            starLast_ = (star_.pos - (double)k) < 1.5 * chunkSteps ? k - 1 : k;
        }
        starSrc_ = src;
    }
    if (k != starLast_)
    {
        starLast_ = k;
        if (starOn_ && eucStars_ == 0) starTrigger(k);
    }
    // 1.61 Euc Stars: a star on every hit of the Euclidean pattern (Step Chance / Human thin and loosen
    // them; Star Density is not used); the star clock above still runs (CAPTURE / RECALL, back to Off).
    if (eucStars_ != 0 && rhyFire_ && starOn_ && Rhythm::euclid(rhyK_, eucStars_, rhy_.steps, eucRot_))
        starTrigger(rhyK_ + (int64_t(1) << 40), rhyFireLvl_, true);

    // Level: ~30 ms glide, then a linear ramp across the chunk in the render.
    starLvl_ += ctrlCoef_ * (starLvlT_ - starLvl_);
    if (std::fabs(starLvlT_ - starLvl_) < 1.0e-7f) starLvl_ = starLvlT_;
    starA0_ = starA1_; starA1_ = starLvl_;
    // Ringing stars follow the drone's common pitch movement (wow, bend, pitch mod, Doppler).
    bool any = false;
    float mul = 0.0f;
    for (auto& v : stars_)
    {
        if (!v.on) continue;
        if (!any)
        {
            float c = wowCents_ + bendCents_ + modCents_;
            if (bhCents_ != 0.0f) c += bhCents_;   // 1.53 redshift
            if (progLay_ != 0.0f) c += progLay_;   // 1.56 Parallel chord progression (glides with the drone)
            mul = std::exp2(c / 1200.0f) / sr_; any = true;
        }
        v.inc = clamp(v.hz * mul, 0.0f, 0.12f);   // modulator runs at 3x: stays below Nyquist
    }
    starsActive_ = any;
}

// Step k: fire with probability Star Density; note, velocity and pan from (seed, k).
inline void Nebula::starTrigger(int64_t k, float lvl, bool euc)
{
    float u[5];
    Stars::step(Stars::seed(evo_.varSeed), k, u);
    if (!euc && u[0] >= starDens_) return;
    // Stars shine only while the drone has a note on; they take its pitch classes.
    uint16_t mask = 0;
    bool drone = false;
    for (const auto& v : voices_)
        if (v.env.isActive() && (v.gate || v.held) && v.note >= 0)
        {
            drone = true;
            mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));   // 1.42: moved pitch classes when Diatonic
            for (const auto& sl : v.slots)
                if (sl.gT > 0.0f) mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note + sl.off)));
        }
    if (!drone) return;
    if (!starChord_ && scaleMask_ != 0)
    {
        mask = 0;
        for (int p = 0; p < 12; ++p)
            if (Harmony::inScale(scaleMask_, root_, p)) mask |= (uint16_t)(1u << p);
    }
    const int base = 60 + root_ + 12 * starOct_;
    int cand[Stars::kMaxCand], nc = 0;
    for (int n = base; n <= base + 12 * starRange_ && nc < Stars::kMaxCand; ++n)
        if (n >= 12 && n <= 120 && ((mask >> Harmony::pc(n)) & 1u)) cand[nc++] = n;
    if (nc == 0) return;
    const int note = cand[std::min(nc - 1, (int)(0.5f * (u[1] + u[2]) * (float)nc))];   // favours the middle
    const float cents = tuning_ != 0 ? centerCents_ + Harmony::justDev(note - centerPc_) : 0.0f;

    // Four notes at most: a fifth steals the quietest (25 ms fade-out), never cuts it.
    int live = 0, quiet = -1;
    float qa = 1.0e9f;
    for (int i = 0; i < Stars::kPool; ++i)
    {
        const Stars::Voice& v = stars_[i];
        if (!v.on || v.dying) continue;
        ++live;
        const float a = v.amp + (v.atkLeft > 0 ? 1.0f : 0.0f);
        if (a < qa) { qa = a; quiet = i; }
    }
    if (live >= Stars::kLive && quiet >= 0)
    {
        Stars::Voice& q = stars_[quiet];
        q.dying = true;
        q.dec = starKill_;
        if (q.atkLeft > 0) q.atkLeft = 0;
    }
    int slot = -1;
    for (int i = 0; i < Stars::kPool; ++i) if (!stars_[i].on) { slot = i; break; }
    if (slot < 0) return;

    Stars::Voice& v = stars_[slot];
    v = Stars::Voice();
    v.on = true;
    v.hz = 440.0f * std::exp2(((float)(note - 69) * 100.0f + cents) / 1200.0f);
    float vel = 0.55f + 0.45f * u[3];
    if (lvl != 1.0f) vel *= lvl;   // 1.61 Human
    const float pan = (2.0f * u[4] - 1.0f) * starWidth_;
    v.gL = vel * std::sqrt(0.5f * (1.0f - pan));
    v.gR = vel * std::sqrt(0.5f * (1.0f + pan));
    const float atkMs = 30.0f - 25.0f * starTone_;             // soft (30 ms) .. struck (5 ms)
    v.atkLeft = std::max(1, (int)(atkMs * 0.001f * sr_));
    v.atkStep = 1.0f / (float)v.atkLeft;
    v.dec = std::exp(-6.9078f / (starLen_ * sr_));             // -60 dB after Star Length
    v.idx = (0.03f + 0.45f * starTone_) * (0.6f + 0.4f * vel); // brightness (cycles of PM)
    v.idxDec = std::exp(-2.3026f / (std::max(0.05f, 0.3f * starLen_) * sr_));   // -20 dB at 30 %
}

// Stars into the synth bus (before the movement stage and the FX). The level ramps by
// absolute position in the chunk, so a split chunk renders the same samples.
inline void Nebula::renderStars(float* outL, float* outR, int from, int n, int phase)
{
    const float d = (starA1_ - starA0_) / (float)kChunk;
    bool any = false;
    for (auto& v : stars_)
    {
        if (!v.on) continue;
        // 1.20.1 (Phase 29, CPU; same output bit for bit): the star in a local copy (registers:
        // the output stores cannot alias it); same ticks, same expressions, same early stop.
        Stars::Voice sv = v;
        const float a0 = starA0_;
        for (int i = 0; i < n; ++i)
        {
            const float s = Stars::tick(sv) * (a0 + d * (float)(phase + 1 + i));
            outL[from + i] += s * sv.gL;
            if (outR != outL) outR[from + i] += s * sv.gR;
            if (!sv.on) break;
        }
        v = sv;
        any = any || v.on;
    }
    starsActive_ = any;
}

// ---- 1.22 Water (stage in NebulaWater.h) ----------------------------------------------
// The key of this tick for the Water stage: Root, Scale, Tuning and the pitch classes the
// drone is sounding (like starTrigger()), then the stage's own tick (events, levels).
inline void Nebula::waterTick()
{
    Water::Key key;
    key.root = root_; key.scale = scaleMask_; key.tuning = tuning_;
    key.centerPc = centerPc_; key.centerCents = centerCents_;
    key.shift = bhCents_;   // 1.53: new tuned water events take the redshift
    if (progLayT_ != 0.0f) key.shift += progLayT_;   // 1.56: and the chord they land in (Parallel)
    for (const auto& v : voices_)
        if (v.env.isActive() && (v.gate || v.held) && v.note >= 0)
        {
            key.drone = true;
            key.chord |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));   // 1.42: moved when Diatonic
            for (const auto& sl : v.slots)
                if (sl.gT > 0.0f) key.chord |= (uint16_t)(1u << Harmony::pc(progPc(v.note + sl.off)));
        }
    // 1.36: the water clock. Free: k = clock / 32 + waterOff_ (0 until a RECALL / project load:
    // the 1.35 clock). Water Sync on with the transport playing: k and the grid follow the song
    // position (the same bar plays the same water). CAPTURE stores k, RECALL rewinds the water to
    // it (the events after it repeat; what was ringing keeps ringing).
    const int64_t base = (int64_t)(clock_ / (uint64_t)kChunk);
    if (waterLoadPending_) { waterOff_ = waterLoadK_ - base; waterLoadPending_ = false; }
    int64_t k = base + waterOff_;
    if (captureReq_) waterCap_ = k;
    if (recallReq_ && (capValid_ || captureReq_)) { waterOff_ = waterCap_ - base; k = waterCap_; }
    layers_.water().syncDiv = waterSync_;
    if (waterSync_ != 0)
    {
        if (starSong_ && ppqPerSample_ > 0.0)
        {
            const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
            k = (int64_t)std::floor(ppq * 4096.0);   // > 1 tick apart up to 5000 BPM: unique per tick
            layers_.water().gridPos = ppq / waterDivBeats_ + 1.0e-7;
            layers_.water().gridStep = (double)kChunk * ppqPerSample_ / waterDivBeats_;
        }
        else
        {
            layers_.water().gridStep = (double)kChunk * waterBpm_ / (60.0 * (double)sr_ * waterDivBeats_);
            layers_.water().gridPos = (double)k * layers_.water().gridStep + 1.0e-7;
        }
        layers_.water().stepSec = (float)(waterDivBeats_ * 60.0 / waterBpm_);
        layers_.water().barSec = (float)(beatsPerBar_ * 60.0 / waterBpm_);
    }
    // 1.61 Euc Drops: the tuned events only on the hits of the Euclidean pattern (rhythmTick()).
    layers_.water().euc = eucDrops_ != 0;
    if (layers_.water().euc)
    {
        layers_.water().eucHit = rhyFire_ && Rhythm::euclid(rhyK_, eucDrops_, rhy_.steps, eucRot_);
        layers_.water().eucK = rhyK_;
        const double qps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
        layers_.water().eucSec = (float)((double)rhyBeats_ / (qps * (double)sr_));
        layers_.water().eucBoost = (float)rhy_.steps / (float)std::min(eucDrops_, rhy_.steps);
        if (layers_.water().notes == 0) layers_.water().notes = 1;   // always in key (Free reads Scale; readParams() restores it)
    }
    waterK_ = k;
    layers_.water().tick(Stars::seed(evo_.varSeed) ^ 0x57415452u, k, key);
}

// ---- 1.61 rhythm grid (NebulaRhythm.h) -------------------------------------------------
// Once per chunk, first in controlTick(), only while an Euclid layer or the Steps source runs: the swung
// step under this chunk (song position while the MPC plays, else the free grid from the block start).
// A new step fires once its Human delay has passed (up to 30 ms, at most a quarter of a step), unless
// Step Chance skips it; the Euclid layers then test their own pattern. The Steps source moves to the
// step's level, gliding over Seq Glide of a step.
inline void Nebula::rhythmTick()
{
    rhyFire_ = false;
    if (!rhyTickOn_) return;
    const double qps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
    const double q = rhyQ0_ + (double)(clock_ - blockClock_) * qps;
    int64_t k; float ph;
    Rhythm::swung(q / (double)rhyBeats_ + 1.0e-7, rhy_.swingO, k, ph);
    rhyK_ = k;
    const float stepSec = (float)((double)rhyBeats_ / (qps * (double)sr_));
    if (k != rhyFiredK_)
    {
        const float d = rhy_.human > 0.0f
                      ? rhy_.human * std::min(0.25f, 0.03f / std::max(stepSec, 1.0e-3f)) * Rhythm::rnd(rhy_.seed, 2, k) : 0.0f;
        if (ph >= d)
        {
            rhyFiredK_ = k;
            if (!(rhy_.chance < 1.0f && Rhythm::rnd(rhy_.seed, 0, k) >= rhy_.chance))
            {
                rhyFire_ = true;
                rhyFireLvl_ = rhy_.human > 0.0f ? 1.0f - 0.35f * rhy_.human * Rhythm::rnd(rhy_.seed, 1, k) : 1.0f;
            }
        }
    }
    if (seqOn_)
    {
        if (k != seqK_) { seqK_ = k; seqT_ = rhy_.lvl[Rhythm::patStep(k, rhy_.steps)]; }
        const float g = seqGlide_ * stepSec / 3.0f;   // ~95 % of the way in Seq Glide of a step
        const float c = g > 1.0e-4f ? 1.0f - std::exp(-(float)kChunk / (sr_ * g)) : 1.0f;
        seqVal_ += c * (seqT_ - seqVal_);
        if (std::fabs(seqT_ - seqVal_) < 1.0e-6f) seqVal_ = seqT_;
    }
}

// ---- 1.62 Cosmos (NebulaCosmos.h) ------------------------------------------------------
// Once per chunk after waterTick(), only while COSMOS is on or the stage still sounds. The key: the scale's
// pitch classes (or, with Scale Free, the sounding notes' ones), tuned like the drone (Just / Cosmic: the
// same cents as the voices); its table of note frequencies is rebuilt only when it changes. New events take
// the Black Hole's redshift and a Parallel progression (like the water's tuned events). Euc Pulsar: the
// clicks on the hits of the rhythm grid's Euclidean pattern (rhythmTick()).
// 1.64: the key table is keyTable() (shared with Endless and Satellite; keyDrone_ = a note sounds).
inline bool Nebula::keyTable()
{
    uint16_t mask = 0;
    bool drone = false;
    for (const auto& v : voices_)
        if (v.env.isActive() && v.note >= 0)
        {
            if (v.gate || v.held) drone = true;
            if (scaleMask_ == 0) mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));
        }
    if (scaleMask_ != 0)
    {
        mask = 0;
        for (int p = 0; p < 12; ++p)
            if (Harmony::inScale(scaleMask_, root_, p)) mask |= (uint16_t)(1u << p);
    }
    if (mask == 0) mask = (uint16_t)(1u << root_);
    uint32_t cb;
    std::memcpy(&cb, &centerCents_, 4);
    const uint64_t sig = (uint64_t)mask | ((uint64_t)(root_ & 15) << 12) | ((uint64_t)(tuning_ & 15) << 16)
                       | ((uint64_t)(centerPc_ & 15) << 20) | ((uint64_t)cb << 32);
    keyDrone_ = drone;
    if (sig != cosSig_)
    {
        cosSig_ = sig;
        ++cosGen_;
        for (int n = 0; n < 128; ++n)
        {
            if (!((mask >> Harmony::pc(n)) & 1u)) { cosHz_[n] = 0.0f; continue; }
            const float cents = tuning_ != 0 ? centerCents_ + Harmony::justDev(n - centerPc_) : 0.0f;
            cosHz_[n] = 440.0f * std::exp2(((float)(n - 69) * 100.0f + cents) / 1200.0f);
        }
        return true;
    }
    return false;
}

inline void Nebula::cosTick()
{
    keyTable();
    const bool drone = keyDrone_;
    float shift = bhCents_;
    if (progLayT_ != 0.0f) shift += progLayT_;
    const float mul = shift != 0.0f ? std::exp2(shift / 1200.0f) : 1.0f;
    const bool euc = eucPulsar_ != 0;
    const bool hit = euc && rhyFire_ && Rhythm::euclid(rhyK_, eucPulsar_, rhy_.steps, eucRot_);
    layers_.cosmos().tick(Stars::seed(evo_.varSeed) ^ 0x434F534Du, (int64_t)(clock_ / (uint64_t)kChunk), drone, cosHz_, cosGen_,
              mul, euc, hit, rhyFireLvl_);   // "COSM"
}

// ---- 1.64 Endless + Satellite (NebulaSky.h) -----------------------------------------------
// Once per chunk after cosTick(), only while Endless or Satellite is above 0 or still sounds. The key table
// is the one Cosmos uses (keyTable(): the scale's notes, or with Scale Free the sounding notes', tuned like
// the drone); the pitch factor is the Black Hole's redshift and a Parallel progression, like Cosmos.
inline void Nebula::skyTick()
{
    keyTable();
    float shift = bhCents_;
    if (progLayT_ != 0.0f) shift += progLayT_;
    const float mul = shift != 0.0f ? std::exp2(shift / 1200.0f) : 1.0f;
    layers_.sky().tick(Stars::seed(evo_.varSeed) ^ 0x534B5900u, (int64_t)(clock_ / (uint64_t)kChunk), keyDrone_, cosHz_, cosGen_,
              root_, mul);   // "SKY"
}

// ---- 1.67 City (NebulaCity.h) ---------------------------------------------------------------
// Once per chunk after skyTick(), only while CITY is on or the stage still sounds. The key table is the one Cosmos
// uses (keyTable()); the hum sits on Root; the pitch factor is the Black Hole's redshift and a Parallel
// progression, like Cosmos.
inline void Nebula::cityTick()
{
    keyTable();
    float shift = bhCents_;
    if (progLayT_ != 0.0f) shift += progLayT_;
    const float mul = shift != 0.0f ? std::exp2(shift / 1200.0f) : 1.0f;
    layers_.city().tick(Stars::seed(evo_.varSeed) ^ 0x43495459u, (int64_t)(clock_ / (uint64_t)kChunk), keyDrone_, cosHz_, cosGen_,
               root_, mul);   // "CITY"
}

// ---- harmony (tables in NebulaHarmony.h) -------------------------------------------
// Harmony step on the 128-sample grid: the step's random numbers come from the evolution
// clock (seeded like the lanes), then every sounding voice updates its chord-tone slots.
inline void Nebula::harmonyTick()
{
    const double tt = evo_.t / kHarmSeg;
    const int64_t j = (int64_t)std::floor(tt);
    auto u = [&](int lane) { return clamp(0.5f * (lanes_.seedRnd(lane, j) + 1.0f), 0.0f, 0.9999f); };
    hU_[0] = u(8); hU_[1] = u(9); hU_[2] = u(10);
    for (auto& v : voices_) if (v.env.isActive()) assignTones(v, false);
}

// 1.10 Colour: the sounding pitch classes (strongest first) and the vowel motion, on the
// 128-sample grid. Pitch = note + oscillator offset + tuning (Just / Cosmic) + chord-tone
// offsets + pitch bend / mod-matrix pitch; weights = envelope x velocity x level.
// 1.19 (Phase 26): the Grain / Strings destinations of the mod matrix and Express (slewed
// modCur_, like every destination) for the FX tick at clock_. Read by the stages when they latch.
inline void Nebula::stageModSnapshot()
{
    const uint32_t i = (uint32_t)(clock_ / kFxTick) & (uint32_t)(kRing - 1);
    GrainCloud::Mod& g = grainRing_[i];
    g.mix = modCur_[Move::kGrainMix]; g.size = modCur_[Move::kGrainSize];
    g.dens = modCur_[Move::kGrainDens]; g.spray = modCur_[Move::kGrainSpray];
    SympStrings::Mod& s = strRing_[i];
    s.mix = modCur_[Move::kStrMix]; s.decay = modCur_[Move::kStrDecay]; s.bright = modCur_[Move::kStrBright];
    s.prog = progLay_;   // 1.56: the Parallel chord progression, per tick (block-size independent)
}

inline void Nebula::colourSnapshot(Colour::Tick& t)
{
    t.vowelMod = vowelMove_ * 2.0f * lane_[4];
    t.fmMod = t.rsMod = 0.0f;
    if (extMod_)   // 1.36 routes (slewed modCur_, latched with the rest of the tick)
    {
        if (modCur_[Move::kVowel] != 0.0f) t.vowelMod += 2.0f * modCur_[Move::kVowel];
        t.fmMod = 0.6f * modCur_[Move::kFmtMix];
        t.rsMod = 0.6f * modCur_[Move::kResoMix];
    }
    float pc[24], w[24]; int m = 0;
    auto add = [&](float cents, float wt)
    {
        if (wt <= 1.0e-4f) return;
        const float p = cents - 1200.0f * std::floor(cents / 1200.0f);
        for (int i = 0; i < m; ++i)
        {
            float d = std::fabs(p - pc[i]); d = std::min(d, 1200.0f - d);
            if (d < 15.0f) { w[i] += wt; return; }
        }
        if (m < 24) { pc[m] = p; w[m] = wt; ++m; }
    };
    float common = bendCents_ + modCents_ + progCents_;   // 1.39: + the chord progression
    if (bhCents_ != 0.0f) common += bhCents_;            // 1.53: + the Black Hole redshift
    for (const auto& v : voices_)
    {
        if (!v.env.isActive() || v.note < 0) continue;
        const float vw = v.env.level() * v.vel;
        float b = 100.0f * (float)v.note + v.tuneT + v.diaT + common;   // 1.42: + Diatonic
        if (v.gl != 0.0f) b += v.gl;   // 1.74 BED
        add(b + cents1Base_, vw * (0.25f + lvl1_));
        add(b + cents2Base_, vw * lvl2_);
        for (const auto& s : v.slots)
            if (s.gT > 0.0f) add(b + cents1Base_ + s.cT + s.diaT, vw * s.gT * chordLvlT_);
    }
    // Strongest first (stable: equal weights keep their order).
    int idx[24];
    for (int i = 0; i < m; ++i) idx[i] = i;
    for (int i = 1; i < m; ++i)
        for (int j = i; j > 0 && w[idx[j - 1]] < w[idx[j]]; --j) std::swap(idx[j - 1], idx[j]);
    t.n = std::min(m, Colour::kCombs);
    for (int i = 0; i < t.n; ++i) t.pc[i] = pc[idx[i]];
}

// Target tone set of a voice -> slots: common tones stay, new ones fade in, others fade out.
inline void Nebula::assignTones(Voice& v, bool snapNow)
{
    int t[Harmony::kMaxTones + 1];
    // 1.74: in the BED only the triad's first voice carries the program's Drone Voices.
    const bool own = !isBed_ || v.role == 1;
    const int n = Harmony::tones(v.note, own ? chordIdx_ : 0, voicing_, chordOct_, scaleMask_, root_,
                                 own ? harmDrift_ : 0.0f, stab_, hU_[0], hU_[1], hU_[2], t);
    const float gain = n > 0 ? 1.0f / std::sqrt((float)n) : 0.0f;
    const bool just = tuning_ != 0;
    v.tuneT = just ? centerCents_ + Harmony::justDev(v.note - centerPc_) : 0.0f;
    bool keep[kSlots] = {};
    bool placed[Harmony::kMaxTones + 1] = {};
    bool fresh[kSlots] = {};   // 1.42: slots that take a new tone now
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < kSlots; ++k)
        {
            Slot& s = v.slots[k];
            if (keep[k] || s.gT <= 0.0f || s.off != t[i]) continue;
            keep[k] = true; placed[i] = true;
            s.gT = gain;
            s.cT = 100.0f * (float)t[i] + (just ? Harmony::justDev(t[i]) : 0.0f);
            break;
        }
    for (int k = 0; k < kSlots; ++k) if (!keep[k]) v.slots[k].gT = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        if (placed[i]) continue;
        // Only a silent slot is taken (never cut a fading tone); otherwise the tone waits
        // for the next harmony tick.
        int best = -1;
        for (int k = 0; k < kSlots; ++k)
            if (!keep[k] && v.slots[k].g <= 0.0f) { best = k; break; }
        if (best < 0) break;
        Slot& s = v.slots[best];
        keep[best] = true; fresh[best] = true;
        s.off = t[i];
        s.cT = s.c = 100.0f * (float)t[i] + (just ? Harmony::justDev(t[i]) : 0.0f);
        s.gT = gain;
        s.dia = s.diaT = 0.0f;   // 1.42: set by diaTargets() below (a new tone starts at its target)
        s.g = snapNow ? gain : 0.0f;
        s.a0 = s.a1 = s.g * chordLvl_ * 0.5f;
        const uint32_t h = EvoLanes::mix32((uint32_t)(v.note * 131 + t[i] + 64) ^ (orderCounter_ * 0x9E3779B9u));
        s.oL.setPhase((float)(h >> 8) * (1.0f / 16777216.0f));
        s.oR.setPhase((float)(EvoLanes::mix32(h) >> 8) * (1.0f / 16777216.0f));
    }
    if (snapNow) v.tune = v.tuneT;
    // 1.42 Diatonic: per-note / per-tone targets (only touched while Diatonic runs or is gliding back).
    bool dia = diaOn_ || v.diaT != 0.0f || v.dia != 0.0f;
    for (int k = 0; k < kSlots && !dia; ++k) dia = v.slots[k].diaT != 0.0f || v.slots[k].dia != 0.0f;
    if (dia)
    {
        diaTargets(v, snapNow);
        for (int k = 0; k < kSlots; ++k)
            if (snapNow || fresh[k]) v.slots[k].dia = v.slots[k].diaT;   // a new tone starts at its target
    }
}

inline void Nebula::snapControls()
{
    for (int k = 0; k < kMaxUni; ++k) { g1L_[k] = g1LT_[k]; g1R_[k] = g1RT_[k]; g2L_[k] = g2LT_[k]; g2R_[k] = g2RT_[k]; }
    pos1_ = pos1T_; pos2_ = pos2T_; cents1_ = cents1T_; cents2_ = cents2T_; chordLvl_ = chordLvlT_;
    sub_ = subT_; noise_ = noiseT_; cutLog_ = cutLogT_;
}
