// Nebula - the life cycle: constructor, prepare(), reset() (the parameters come from NebulaParams.h, the factory
// programs from ProgramBank).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. MUTATE: NebulaMutator.h; the state format: NebulaStateCodec.h.
#pragma once

inline Nebula::Nebula(Nebula* top) : mpc::Plugin(makeInfo()), DuoState(this, top), looper_(true, top ? nullptr : &Nebula::bedJob, this)
{
    using namespace mpc;
    // List Content/Textures/*.wav first (names only; the audio is loaded in prepare()): the
    // TEX programs below pick their texture by file name, the Texture choices are the file names.
    texBank_.scan(mpc::contentPath("Textures"));
    // The Water bed recording (Content/Water/water_bed.wav; missing -> the Hiss bed plays).
    layers_.water().loadBed(mpc::contentPath("Water/water_bed.wav"));
    // The Rain scene's recorded rain (Content/Water/rain_bed.wav, CC0; missing -> a synthetic patter).
    layers_.water().loadRain(mpc::contentPath("Water/rain_bed.wav"));
    defineParams();

    WavetableSine::lookup(0.0f);   // build the shared sine table here, not on the audio thread

    // The factory programs (NebulaPrograms.h), in the MPC's list order. Every program starts from the defaults of
    // the parameters defined so far; the later stages (defined after the programs) start from their own tables.
    {
        float def[kNumParams] = {};
        for (int i = 0; i < kQuality; ++i) def[i] = param(i).def;
        for (int k = 0; k < kNumColour; ++k) def[kVowel + k] = param(kVowel + k).def;
        for (int k = 0; k < kNumGrain; ++k) def[kGrainMix + k] = kGrainDef[k];
        for (int k = 0; k < kNumStr; ++k) def[kStrMix + k] = kStrDef[k];
        for (int k = 0; k < kNumTex; ++k) def[kTexMix + k] = kTexDef[k];
        for (int k = 0; k < kNumWater; ++k) def[kWaterOn + k] = kWaterDef[k];
        for (int k = 0; k < kNumLate; ++k) def[kLateFirst + k] = kLateDef[k];
        for (int k = 0; k < kNumTail; ++k) def[tailParam(k)] = tailDef(k);
        progs_.build(def, [this](const char* file) { return texSlotOf(file); });
        for (int k = 0; k < progs_.size(); ++k) addProgram(progs_.names()[(size_t)k].c_str(), progs_.values(k));
    }

    defineLateParams();
    pairInit();   // the DUO pairs' program numbers (the program names are known now)
    if (numParams() != kNumParams) mpc::log("Nebula: parameter count mismatch");
    live_.soundInit(progs_.names());   // the SOUNDS page's programs
    live_.init();   // which parameters a scene / a program glide moves (NebulaLive.h)
    for (int i = 0; i < kNumParams; ++i) globalAt_[i] = isGlobal(i) ? 1 : 0;   // DUO: the values both engines share

    // B = what selecting the program sets: its values before Quality + its Colour values (the
    // Sync params are discrete). Morphed: every continuous (Float) parameter a program sets.
    // Not morphed (stay A): waves, octaves, semitones, Unison, Voices, HOLD / Hold Mode / RELEASE,
    // Dly Sync / Div, Freeze, Evo Freeze, Orbit / Orbit Len, the buttons, harmony choices (Drone
    // Voices, Voicing, Chord Oct, Root, Scale, Tuning, Planet), LFO shapes, mod sources /
    // destinations, Fly Dir / Source / Note, CONSTELL, Star Sync / Div / Notes / Range / Oct,
    // Express destinations, Press Curve, Rev Mode, Shim Intvl, Quality, Mutate, Out L / R, Freeze Mode,
    // LFO / Orbit Sync and Div, Morph Target / Morph. Mod-matrix and Express depths are routed:
    // they morph to B's depth only where A and B share the route, else they fade out.
    morph_.init(*this, kNumParams, progs_.size());
    for (int g = 0; g < progs_.size(); ++g)
    {
        for (int i = 0; i < kQuality; ++i) morph_.setValue(*this, g, i, progs_.values(g)[(size_t)i]);
        for (int k = 0; k < kNumColour; ++k) morph_.setValue(*this, g, kVowel + k, progs_.colour(g)[(size_t)k]);
        for (int k = 0; k < kNumGrain; ++k) morph_.setValue(*this, g, kGrainMix + k, progs_.grain(g)[(size_t)k]);
        for (int k = 0; k < kNumStr; ++k) morph_.setValue(*this, g, kStrMix + k, progs_.strings(g)[(size_t)k]);
        for (int k = 0; k < kNumTex; ++k) morph_.setValue(*this, g, kTexMix + k, progs_.texture(g)[(size_t)k]);
        for (int k = 0; k < kNumWater; ++k) morph_.setValue(*this, g, kWaterOn + k, progs_.water(g)[(size_t)k]);
        for (int k = 0; k < kNumLate; ++k)
            if (kLateFirst + k != kLoopOn && kLateFirst + k != kLoopRec && kLateFirst + k != kCpuGuard && kLateFirst + k != kCollapse)   // performance / a setting: kept
                morph_.setValue(*this, g, kLateFirst + k, progs_.late(g)[(size_t)k]);
        for (int k = 0; k < kNumTail; ++k) morph_.setValue(*this, g, tailParam(k), progs_.tail(g)[(size_t)k]);
    }
    // The continuous Grain params morph too (Grain Pitch / Grain Freeze are discrete: stay A), so do the
    // continuous Strings params (Str Range is discrete: stays A), the Texture ones (Texture / Tex Pitch: stay A),
    // the Water ones (WATER, Scene, Drop Source / Notes, Bed: stay A) and the late ones (Mono Freq, Pulse, Pulse
    // Width, Strum, Strum Ring; Mono Bass, Pulse Div / Shape, Strum Mode / Div: stay A).
    for (int i = 0; i < kNumParams; ++i)
        if ((i < kQuality || (i >= kVowel && i < kVowel + kNumColour) || (i >= kGrainMix && i < kLiveFirst) || isTail(i))   // + the program tail (rhythm, Cosmos, extras)
            && param(i).kind == mpc::Param::Kind::Float)
            morph_.morphParam(i);
    for (int s = 0; s < Move::kSlots; ++s) morph_.route(*this, kM1Src + 3 * s + 2, kM1Src + 3 * s, kM1Src + 3 * s + 1);
    for (int r = 0; r < 4; ++r) morph_.route(*this, kPrsDst1 + 2 * r + 1, kPrsDst1 + 2 * r, -1);
}

// The sample rate: every rate-dependent coefficient and line of the engines (the only allocation besides the
// constructor), then a hard reset.
inline void Nebula::prepare(double sampleRate, int /*maxBlockSize*/)
{
    std::unique_lock<std::mutex> lk(bedM_, std::defer_lock);
    if (!inner_) lk.lock();   // 1.77: the worker may be making an engine
    sr_ = (float)sampleRate;
    guard_.reset();   // unthinned
    vox_.filter().invalidate();   // rate-dependent caches (the voice filter's: shared low-pass, filter 2)
    for (auto& v : vox_)
    {
        v.fl.setSampleRate(sampleRate); v.fr.setSampleRate(sampleRate);
        v.env.setSampleRate(sampleRate);
        v.envAtk = v.envRel = -1.0f;    // coefficients depend on the rate: set() again
    }
    vox_.synth().prepare(sampleRate);   // the noise filters, the tuning glide, the noise tone set again
    effects_.prepare(sampleRate);   // the bus effects (their lines are allocated here, never in process())
    layers_.prepare(sr_, grainRing_, strRing_);   // the layers (their lines are allocated here, never in process())
    looper_.prepare(sr_, getBool(kLoopOn));   // 1.51.1: the take buffer only with Loop On, else on first use (worker; NebulaLoop.h)
    // 1.20: Texture files decoded / resampled here (only when the rate changed), never in process().
    if (!inner_) texBank_.load(sr_);   // 1.74: the second engine plays the outer instance's files
    vox_.synth().tex().prepare(sr_);
    vox_.filter().prepare(sr_, kMaxVoices);   // the comb lines of the voice filter (allocated here, never in process())
    for (auto& v : vox_) { v.tx.h[0].d = nullptr; v.tx.h[1].d = nullptr; }
    ctrlCoef_ = 1.0f - std::exp(-(float)kChunk / (0.03f * sr_));    // ~30 ms glide at chunk rate
    vc_.driftCoef = 1.0f - std::exp(-(float)kChunk / (1.5f * sr_));    // ~1.5 s drift glide
    bh_.driftCoef0 = vc_.driftCoef;                                         // 1.53: Black Hole time dilation scales it
    bh_.coef = 1.0f - std::exp(-(float)kChunk / (0.1f * sr_));       // 1.53: ~0.1 s horizon glide
    bh_.centsCoef = 1.0f - std::exp(-(float)kChunk / (0.3f * sr_));  // 1.53: ~0.3 s redshift glide
    fadeStep_ = (float)kChunk / (1.5f * sr_);
    stars_.kill = std::exp(-6.9078f / (0.025f * sr_));                // stolen star: -60 dB in 25 ms
    morph_.prepare(sr_, kFxTick);
    live_.prepare(sr_);   // the Safety's time constants
    mod_.prepare(sr_);    // the movement's slews and glides
    hardResetPending_ = true;
    reset();
    if (!inner_) duoPrepare();   // 1.74
}

// A hard reset (prepare(), a new instance), a program change (everything glides, HOLD stays) or the adoption of a
// loaded project (its evolution, captures, held notes), on the audio thread or with the audio stopped.
inline void Nebula::reset()
{
    // A state load in progress (UI thread) re-arms the reset when it ends: wait for it, so a
    // program selected inside loadExtraState() is never mistaken for a program change.
    if (loadingState_.load(std::memory_order_acquire) && !hardResetPending_) return;
    // 1.77: the worker is making this engine anew (the outer instance resting under DUO): it resets it itself.
    if (!inner_ && !hardResetPending_ && making_.load(std::memory_order_acquire) == this) return;
    fxc_.mixLegacy = true; macroSettledPrev_ = false;   // 1.50.3: see the mix ramps (EffectsEngine::process())
    const uint32_t seq = stagedSeq_.load(std::memory_order_acquire);
    const bool newState = seq != adoptedSeq_;
    const bool hardReset = hardResetPending_;   // 1.60 (liveReset below)
    if (newState) adoptEvoState();   // before targets are computed

    if (hardResetPending_)
    {
        hardResetPending_ = false;
        for (auto& v : vox_) { v.env.reset(); v.fl.reset(); v.fr.reset(); v.f2l.reset(); v.f2r.reset(); v.note = -1; v.gate = v.held = false; v.role = -1; v.gl = v.glLen = v.oc1 = v.oc2 = 0.0f; }
        vox_.clearKeys();
        clock_ = 0;
        morph_.snap(get(kMorph) * 0.01f, getInt(kMorphTgt), clock_);   // 1.14: no glide on open
        readParams(nullptr);   // targets first, so the FX resets below start at them
        mod_.resetLanes();   // the evolution lanes start where they are, no recall glide
        // The movement: no Flyby pass, the slews from the next tick, the sources from their start (unless this
        // reset adopted a project that saved them).
        mod_.hardReset(newState && stagedHasSrc_);
        vox_.prog().reset();   // the chord progression: no step, at the root
        for (auto& v : vox_) { v.dia = v.diaT = 0.0f; for (auto& s : v.slots) s.dia = s.diaT = 0.0f; }
        for (auto& sv : stars_.voices) sv = Stars::Voice();
        stars_.last = (int64_t)std::floor(stars_.clock.pos);
        stars_.src = 0;
        stars_.lvl = stars_.lvlT; stars_.a0 = stars_.a1 = stars_.lvl;
        modTick(false);
        bh_.state = BhControl::kIdle; bh_.c = bh_.c0 = bh_.p = 0.0f; bh_.press = false; layers_.blackHole().reset();   // 1.53
        bh_.stateSnap.store(-1, std::memory_order_relaxed);
        bhTick(false);   // 1.53: the horizon at its value (no glide on open)
        evolveTick(false);
        layoutUnison();
        harmonyTick();
        snapControls();
        vox_.synth().resetNoise();
        layers_.colour().reset(); colourSnapshot(colRing_[(clock_ / kFxTick) & (kRing - 1)]); layers_.colour().snap();
        stageModSnapshot();   // 1.19: Grain / Strings modulation as it is now (modTick above)
        layers_.grain().reset(); layers_.grain().snap(clock_);
        layers_.strings().reset(); layers_.strings().snap(clock_);
        vox_.synth().tex().reset();   // 1.20: mix at its value (no glide on open), scan from 0
        // 1.31 filter: at its settings, no crossfade; comb lines cleared.
        vox_.filter().reset(vc_);   // the voice filter at its configuration, no crossfade
        subStep_ = f1Step_ = f2Step_ = shStep_ = 0;   // 1.55 (the next control tick sets them from the routes)
        scnStep_ = dlyStep_ = ensStep_ = revStep_ = 0;   // 1.80
        vox_.filter().clearComb();
        layers_.resetGenerators();   // Water at its levels (noise reseeded); Cosmos, Sky, City silent until the next note
        mod_.resetTide();   // the Tide from its start
        rhythm_.firedK = INT64_MIN; rhythm_.fire = false; rhythm_.seqK = INT64_MIN; rhythm_.seqVal = rhythm_.seqT = 0.0f;   // 1.61
        vox_.strum().reset(vox_);
        // The bus effects at their controls, silent (the shared output stage of DUO's two engines stays).
        fillBus(snap_.bus);
        effects_.hardReset(fxc_, snap_.bus, fxMod_, dbToGain(pv(kMaster)), !engOnly_);
        vox_.resetHold(getBool(kHold), getInt(kHoldMode));
    }
    else if (!newState)
    {
        // Program change: keep HOLD, its mode and the drone; everything else glides.
        set(kHold, vox_.holdLatched() ? 1.0f : 0.0f);
        set(kHoldMode, (float)vox_.holdModeSeen());
        // 1.74: with DUO on the key (Root, Scale, Tuning, Planet) is the player's, so SOLO and BED stay together.
        if (duoKeyOk_ && getBool(kDuo))
            for (int k = 0; k < 4; ++k) values_[(size_t)kDuoKey[k]]->store(duoKeyN_[k], std::memory_order_relaxed);
    }
    // Edge-triggered buttons: a program change or state load is not a press.
    vox_.seeRelease(getBool(kReleaseBtn));
    lastCapBtn_ = getBool(kCapture);
    lastRecBtn_ = getBool(kRecall);
    lastReEvoBtn_ = getBool(kReEvolve);
    lastFlyBtn_ = getBool(kFlyBtn);
    lastLoopBtn_ = getBool(kLoopRec);   // 1.40
    bh_.lastBtn = getBool(kCollapse); bh_.press = false;   // 1.53
    if (newState) { loopNoAuto_ = getBool(kLoopOn); loopPressPending_ = false; }   // a project's Loop On never records by itself
    mod_.dropRequests();   // CAPTURE, RECALL, RE-EVOLVE, FLYBY

    if (newState)
    {
        adoptedSeq_ = seq;
        const int mode = getInt(kHoldMode);
        if (!inner_ && setSt_.load(std::memory_order_acquire) == 3) soloE().bedRole(false);   // 1.77: a project in the middle of SET AS BED
        if (!under_ && getBool(kHold) && mode != kModeNormal && stagedCount_ > 0)
        {
            releaseHeld();
            for (int i = 0; i < stagedCount_; ++i) startVoice(stagedNotes_[i], stagedVels_[i], true);
            vox_.adoptHeld(mode);
        }
        publishHeld();
    }
    // 1.60: an opened instance / a loaded project starts still (no glide, journey or fade); a program
    // change stops the journey and, with Seamless, glides from the sound before it.
    {   // 1.77: a preset for one engine of DUO: the shared output stage goes on
        const bool was = engOnly_;
        if (newState && keepG_.exchange(false, std::memory_order_acq_rel)) engOnly_ = true;
        // 1.79: a loaded project keeps its SOUNDS page (schema 52 on: 1.74+, which all save it; 1.73 is schema 51 too,
        // but 1.72's schema 51 projects do not have it).
        liveReset(hardReset || newState, newState && stagedSchema_ >= 52);
        engOnly_ = was;
    }
    publishEvo();
    // 1.13.1: the loaded state is now live; saveExtraState() reads the published snapshot again.
    if (newState && stagedSeq_.load(std::memory_order_acquire) == seq) loadedPending_.store(false, std::memory_order_release);
}
