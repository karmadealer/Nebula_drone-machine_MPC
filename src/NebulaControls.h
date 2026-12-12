// Nebula - per-block parameter read, mood macros, unison layout.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. Moved verbatim in 1.12.4 (Phase 12).
#pragma once

// The block's controls from its parameter snapshot (filled here; ctx may be null in reset()). Evolved targets
// are computed at the control ticks from the bases read here.
inline void Nebula::readParams(const mpc::ProcessContext* ctx)
{
    fillSnapshot(snap_);
    const ParamSnapshot& ps = snap_;
    voiceLimit_ = clamp(ps.global.voices, 2, kMaxVoices);
    unison_ = clamp(ps.global.unison, 1, kMaxUni);
    // 1.9 Quality: Eco caps the unison (the extra oscillators fade out through the unison
    // gain glide) and runs the Classic reverb (Lush crossfades out); High oversamples the tape.
    quality_ = clamp(ps.global.quality, 0, 2);
    if (quality_ == kQEco && unison_ > kEcoUni) unison_ = kEcoUni;
    // 1.49 CPU Guard: while it thins, a lower unison (faded through the unison gain glide, like Eco)
    // and fewer voices for new notes. Level 0 caps nothing (the values above, bit for bit).
    if (guardLevel_ > 0)
    {
        unison_ = std::min(unison_, kGuardUni[guardLevel_]);
        voiceLimit_ = std::min(voiceLimit_, kGuardVox[guardLevel_]);
    }
    fxc_.hiT = quality_ == kQHigh ? 1.0f : 0.0f;
    fxc_.eco = quality_ == kQEco;
    // 1.10 Colour (stage skipped while both mixes are 0).
    layers_.colour().fmMixT = clamp(ps.colour.fmtMix * 0.01f, 0.0f, 1.0f);
    layers_.colour().vowelT = clamp(ps.colour.vowel * 0.04f, 0.0f, 4.0f);
    layers_.colour().shiftT = clamp(ps.colour.fmtShift, -12.0f, 12.0f);
    layers_.colour().rsMixT = clamp(ps.colour.resoMix * 0.01f, 0.0f, 1.0f);
    layers_.colour().decayS = clamp(ps.colour.resoDecay, 0.2f, 12.0f);
    layers_.colour().bright = clamp(ps.colour.resoBright * 0.01f, 0.0f, 1.0f);
    layers_.colour().eco = quality_ == kQEco;
    vowelMove_ = clamp(ps.colour.vowelMove * 0.01f, 0.0f, 1.0f);
    // 1.15 Grain (stage skipped while Grain Mix is 0; values latched on the 128 grid).
    layers_.grain().mixT = clamp(ps.grain.mix * 0.01f, 0.0f, 1.0f);
    layers_.grain().muteG = live_.mute(2);   // 1.60 Mute Grain (1 = not muted: the same bits)
    layers_.grain().sizeMsT = clamp(ps.grain.size, 20.0f, 500.0f);
    layers_.grain().densT = clamp(ps.grain.dens, 1.0f, 40.0f);
    layers_.grain().pitchT = clamp(ps.grain.pitch, 0, 4);
    layers_.grain().sprayT = clamp(ps.grain.spray * 0.01f, 0.0f, 1.0f);
    layers_.grain().spreadT = clamp(ps.grain.spread * 0.01f, 0.0f, 1.0f);
    layers_.grain().revT = clamp(ps.grain.rev * 0.01f, 0.0f, 1.0f);
    layers_.grain().freezeT = ps.grain.freeze;
    layers_.grain().poolT = quality_ == kQEco ? GrainCloud::kPoolEco : (quality_ == kQHigh ? GrainCloud::kPoolHigh : GrainCloud::kPoolNormal);
    layers_.grain().seedT = evo_.varSeed;
    // 1.40 Loop Grain: while Loop is On the loop feeds the cloud and opens it by this much.
    if (ps.loop.on && ps.loop.grain > 0.0f)
        layers_.grain().mixT = clamp(layers_.grain().mixT + ps.loop.grain * 0.01f, 0.0f, 1.0f);
    wave1_ = (float)ps.osc.wave1; morph1_ = ps.osc.morph1 * 0.01f;
    wave2_ = (float)ps.osc.wave2; morph2_ = ps.osc.morph2 * 0.01f;
    cents1Base_ = ps.osc.oct1 * 1200.0f + ps.osc.semi1 * 100.0f + ps.osc.fine1;
    cents2Base_ = ps.osc.oct2 * 1200.0f + ps.osc.semi2 * 100.0f + ps.osc.fine2;
    subT_ = ps.osc.sub * 0.01f * 0.8f;
    noiseBase_ = ps.osc.noise * 0.01f * 0.5f;
    noiseTone_ = clamp(ps.osc.noiseTone, 200.0f, 8000.0f);
    cutLogBase_ = std::log2(clamp(ps.filter.cutoff, 40.0f, 18000.0f));
    reso_ = clamp(ps.filter.reso * 0.01f, 0.0f, 0.9f);
    lfoDepth_ = ps.filter.lfoDepth * 0.01f * 1.5f;   // octaves
    lfoInc_ = clamp(ps.filter.lfoRate, 0.01f, 2.0f) * (float)kChunk / sr_;
    drift_ = ps.osc.drift * 0.01f;
    wow_ = ps.osc.wow * 0.01f;
    ampAtk_ = ps.amp.attack; ampRel_ = ps.amp.release; holdFade_ = ps.amp.holdFade;
    ampDec_ = ps.amp.decay; ampSus_ = clamp(ps.amp.sustain / 100.0f, 0.0f, 1.0f);   // 1.35 (100 % = exactly 1)
    atkCurve_ = clamp(ps.amp.atkCurve * 0.01f, -1.0f, 1.0f); relCurve_ = clamp(ps.amp.relCurve * 0.01f, -1.0f, 1.0f);
    fxc_.lowCut = clamp(ps.fx.lowCut, 20.0f, 200.0f);
    fxc_.airDb = ps.fx.air * 0.01f * 8.0f;
    fxc_.drive = ps.fx.drive * 0.01f;
    fxc_.ensMix = ps.fx.ensMix * 0.01f; ensDepthBase_ = ps.fx.ensDepth * 0.01f;
    fxc_.dlyMix = ps.fx.dlyMix * 0.01f;
    fxc_.revMix = clamp(ps.fx.revMix * 0.01f, 0.0f, 1.0f);
    fxc_.master = dbToGain(ps.global.master);
    det_ = ps.osc.detune; spr_ = ps.osc.spread * 0.01f;
    pan1_ = ps.osc.pan1 * 0.01f; pan2_ = ps.osc.pan2 * 0.01f;
    lvl1_ = ps.osc.level1 * 0.01f; lvl2_ = ps.osc.level2 * 0.01f;
    // 1.27 Strum settings (the step clock runs in strumTick()).
    strumAmtT_ = clamp(ps.strum.amt * 0.01f, 0.0f, 1.0f);
    strumMode_ = clamp(ps.strum.mode, 0, 3);
    strumBeats_ = std::max(0.01f, divisionBeats(ps.strum.div));
    {   // 1.33 Strum Poly: N steps in the time of M divisions (1:1 leaves the value as it was)
        const int sp = clamp(ps.strum.poly, 0, PolyRatios::kCount - 1);
        if (sp != 0) strumBeats_ = std::max(0.01, strumBeats_ * (double)PolyRatios::kM[sp] / (double)PolyRatios::kN[sp]);
    }
    // 1.33 subharmonics (chunk glide in controlTick, increments in updateVoiceControl).
    subh1Div_ = clamp(ps.subh.div1, 0, 14) + 2;
    subh2Div_ = clamp(ps.subh.div2, 0, 14) + 2;
    subh1T_ = clamp(ps.subh.lvl1 * 0.01f, 0.0f, 1.0f) * 0.5f;
    subh2T_ = clamp(ps.subh.lvl2 * 0.01f, 0.0f, 1.0f) * 0.5f;
    // 1.34 Cross FM (xfmTick() glides the depth and maps the voices).
    xfmT_ = clamp(ps.xfm.amt * 0.01f, 0.0f, 1.0f);
    xfmMode_ = clamp(ps.xfm.mode, 0, 2);
    xfmTone_ = clamp(ps.xfm.tone * 0.01f, 0.0f, 1.0f);
    strumRing_ = clamp(ps.strum.ring * 0.01f, 0.1f, 8.0f);
    // 1.31 multimode filter (fltTick() crossfades config changes, glides Flt FM).
    fltT_.m1 = clamp(ps.filter.mode1, 0, 5);   // 1.65: + 5 LP24 Warm
    fltT_.m2 = clamp(ps.filter.mode2, 0, 4);
    fltT_.route = fltT_.m2 != 0 ? clamp(ps.filter.route, 0, 1) : 0;   // no filter 2: route moot
    flt2Oct_ = clamp(ps.filter.f2Oct, -4.0f, 4.0f);
    flt2Reso_ = clamp(ps.filter.f2Reso * 0.009f, 0.0f, 0.9f);
    fltFmT_ = clamp(ps.filter.fm * 0.01f, 0.0f, 1.0f);
    // 1.32 shimmer (applied in EffectsEngine::fxTick()).
    fxc_.shimBlend = clamp(ps.fx.shimBlend * 0.01f, 0.0f, 1.0f);
    fxc_.shimMode = clamp(ps.fx.shimMode, 0, 3);

    // Delay time: synced to the MPC tempo (120 BPM if none) or free.
    double bpm = 120.0;
    if (ctx && ctx->transport.tempoValid && ctx->transport.bpm > 1.0) bpm = ctx->transport.bpm;
    fxc_.dlyTarget = ps.fx.dlySync ? beatsToSamples(divisionBeats(ps.fx.dlyDiv), bpm, sr_)
                                   : ps.fx.dlyTime * 0.001f * sr_;
    fxc_.dlyFb = ps.fx.dlyFb * 0.01f; fxc_.dlyTone = ps.fx.dlyTone;
    // 1.16: Freeze Mode Classic = the reverb loop freeze; Spectral = NebulaSpectral.h (the reverb
    // then runs unfrozen underneath).
    const bool spectral = ps.fx.freezeMode == 1;
    fxc_.freezeT = ps.fx.freeze && !spectral ? 1.0f : 0.0f;
    fxc_.specOn = ps.fx.freeze && spectral;
    fxc_.revSize = ps.fx.revSize * 0.01f; fxc_.revPre = ps.fx.revPre; fxc_.revDamp = ps.fx.revDamp * 0.01f;
    bloomBase_ = ps.fx.bloom * 0.01f; shimBase_ = ps.fx.shimmer * 0.01f;
    fxc_.revLush = ps.fx.revMode == 1 && quality_ != kQEco; fxc_.shimInt = ps.fx.shimInt;
    // 1.66 effects. Rev Mode Vast runs on the Lush loop (on the Classic loop in Eco, like Lush); Dly Mode, Dly Sat,
    // Ens Mode (EffectsEngine::fxTick()). Every default = the 1.65 code paths.
    fxc_.revVast = ps.fx.revMode == 2;
    if (fxc_.revVast && quality_ != kQEco) fxc_.revLush = true;
    fxc_.dlyPP = ps.fx.dlyMode == 1;
    fxc_.dlySat = clamp(ps.fx.dlySat * 0.01f, 0.0f, 1.0f);
    fxc_.ensVintage = ps.fx.ensMode == 1;

    // Evolution macros.
    const float segLen = 120.0f * std::pow(60.0f, -clamp(ps.evo.speed * 0.01f, 0.0f, 1.0f));   // s
    evoStep_ = (double)kChunk / ((double)segLen * (double)sr_);
    depth_ = clamp(ps.evo.depth * 0.01f, 0.0f, 1.0f);
    lanes_.randomness = clamp(ps.evo.randomness * 0.01f, 0.0f, 1.0f);
    stab_ = clamp(ps.evo.stability * 0.01f, 0.0f, 1.0f);
    movement_ = clamp(ps.evo.movement * 0.01f, 0.0f, 1.0f);
    lanes_.setVariation(clamp(ps.evo.variation * 0.01f, 0.0f, 1.0f));
    evoFreeze_ = ps.evo.freeze;

    // Harmony & tuning.
    chordIdx_ = clamp(ps.harm.droneVox, 0, Harmony::kNumChords - 1);
    voicing_ = clamp(ps.harm.voicing, 0, 2);
    chordOct_ = clamp(ps.harm.chordOct, -1, 1);
    chordLvlT_ = clamp(ps.harm.chordLvl * 0.01f, 0.0f, 1.0f);
    root_ = clamp(ps.harm.root, 0, 11);
    scaleMask_ = Harmony::scaleMask(ps.harm.scale);
    harmDrift_ = clamp(ps.harm.harmDrift * 0.01f, 0.0f, 1.0f);
    tuning_ = clamp(ps.harm.tuning, 0, 2);
    int planet = ps.harm.planet;
    // 1.74 DUO: one key for both engines. SOLO: Scale Free counts as natural minor (Drone Voices and layers stay in the
    // key of the chords). BED: the SOLO's key; its layers stay on the notes of the chord.
    const bool chords = duoKey_ && ps.harm.bedFrom != 0;   // 1.77: As Played leaves both engines to themselves
    if (chords && !under_ && scaleMask_ == 0) scaleMask_ = duoScale(0);
    if (isBed_) { root_ = bkRoot_; scaleMask_ = bedMask_ != 0 ? bedMask_ : bkMask_; tuning_ = bkTuning_; planet = bkPlanet_; }
    if (tuning_ == 2) Harmony::planet(planet, centerPc_, centerCents_);
    else { centerPc_ = root_; centerCents_ = 0.0f; }
    // 1.18 Strings (stage skipped while Str Mix is 0; values latched on the 128 grid), tuned to
    // the Harmony key just read: Root, Scale, Tuning (Just / Cosmic tonic).
    layers_.strings().mixT = clamp(ps.strings.mix * 0.01f, 0.0f, 1.0f);
    layers_.strings().muteG = live_.mute(3);   // 1.60 Mute Strings
    layers_.strings().decayT = clamp(ps.strings.decay, 1.0f, 30.0f);
    layers_.strings().brightT = clamp(ps.strings.bright * 0.01f, 0.0f, 1.0f);
    layers_.strings().spreadT = clamp(ps.strings.spread * 0.01f, 0.0f, 1.0f);
    layers_.strings().rangeT = clamp(ps.strings.range, 0, 2);
    layers_.strings().detuneT = clamp(ps.strings.detune * 0.01f, 0.0f, 1.0f);
    layers_.strings().countT = quality_ == kQEco ? SympStrings::kEco : (quality_ == kQHigh ? SympStrings::kHigh : SympStrings::kNormal);
    layers_.strings().rootT = root_; layers_.strings().maskT = isBed_ ? bkMask_ : scaleMask_; layers_.strings().tuningT = tuning_;
    layers_.strings().centerPcT = centerPc_; layers_.strings().centerCentsT = centerCents_;
    // 1.20 Texture (stage skipped while Tex Mix is 0; values latched on the 32 grid).
    tex_.mixT = clamp(ps.tex.mix * 0.01f, 0.0f, 1.0f) * live_.mute(4);   // 1.60 Mute Texture (x 1: the same bits)
    tex_.slotT = clamp(ps.tex.slot, 0, TextureBank::kSlots - 1);
    tex_.pitchT = clamp(ps.tex.pitch, 0, 3);
    tex_.scanT = clamp(ps.tex.scan * 0.01f, 0.0f, 1.0f);
    tex_.posT = clamp(ps.tex.pos * 0.01f, 0.0f, 1.0f);
    tex_.grainT = clamp(ps.tex.grain, 20.0f, 2000.0f);
    tex_.toneT = clamp((ps.tex.tone - 50.0f) * 0.02f, -1.0f, 1.0f);
    tex_.widthT = clamp(ps.tex.width * 0.01f, 0.0f, 1.0f);
    tex_.quality = quality_;
    tex_.missingSlot = texMissing_.load(std::memory_order_relaxed);
    // 1.22 Water (stage skipped while WATER is off and nothing rings; events on the 32 grid).
    layers_.water().onT = ps.water.on;
    layers_.water().levelT = clamp(ps.water.level * 0.01f, 0.0f, 1.0f) * live_.mute(0);   // 1.60 Mute Water
    layers_.water().scene = clamp(ps.water.scene, 0, 4);
    layers_.water().depthT = clamp(ps.water.depth * 0.01f, 0.0f, 1.0f);
    // 1.52: Drop Source (kDropSrc) is ignored: one drop model (the modal replica) for every scene.
    layers_.water().densT = clamp(ps.water.dropDens * 0.01f, 0.0f, 1.0f);
    layers_.water().notes = clamp(ps.water.dropNotes, 0, 2);
    layers_.water().amtT = clamp(ps.water.sceneAmt * 0.01f, 0.0f, 1.0f);
    layers_.water().bed = clamp(ps.water.bed, 0, 2);
    layers_.water().bedLvlT = clamp(ps.water.bedLvl * 0.01f, 0.0f, 1.0f);
    layers_.water().wavesT = clamp(ps.water.waves * 0.01f, 0.0f, 1.0f);
    layers_.water().waveSec = clamp(ps.water.wavePer, 4.0f, 16.0f);
    // 1.36 Water Sync: the grid of the tuned water events (Off = free, the 1.35 water).
    {
        static const double kWsBeats[5] = {0.0, 1.0, 0.5, 0.25, 1.0 / 3.0};
        waterSync_ = clamp(ps.water.sync, 0, 4);
        waterDivBeats_ = waterSync_ ? kWsBeats[waterSync_] : 1.0;
        waterBpm_ = bpm;
    }
    layers_.water().abyssT = clamp(ps.water.abyss * 0.01f, 0.0f, 1.0f);
    layers_.water().sonarT = clamp(ps.water.sonar * 0.01f, 0.0f, 1.0f);
    layers_.water().submergeT = clamp(ps.water.submerge * 0.01f, 0.0f, 1.0f);
    layers_.water().widthT = clamp(ps.water.width * 0.01f, 0.0f, 1.0f);
    // 1.62 Cosmos (NebulaCosmos.h; the stage and cosTick() are skipped while COSMOS is off and silent).
    {
        static const float kPulsarHz[8] = {0.25f, 0.5f, 0.748f, 1.0f, 2.0f, 4.0f, 11.19f, 29.95f};   // CP 1919, Vela, Crab
        layers_.cosmos().onT = ps.cosmos.on;
        layers_.cosmos().levelT = clamp(ps.cosmos.level * 0.01f, 0.0f, 1.0f) * live_.mute(5);   // Mute Cosmos
        layers_.cosmos().keyAmt = clamp(ps.cosmos.key * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().widthT = clamp(ps.cosmos.width * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().whis = clamp(ps.cosmos.whistlers * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().fallSec = clamp(ps.cosmos.whisFall, 0.5f, 6.0f);
        layers_.cosmos().chorus = clamp(ps.cosmos.magChorus * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().rise = clamp(ps.cosmos.chorusRise * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().pulsar = clamp(ps.cosmos.pulsar * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().pulsarHz = kPulsarHz[clamp(ps.cosmos.pulsarRate, 0, 7)];
        layers_.cosmos().pTone = clamp(ps.cosmos.pulsarTone * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().hiss = clamp(ps.cosmos.hiss * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().stat = clamp(ps.cosmos.stat * 0.01f, 0.0f, 1.0f);
        layers_.cosmos().toneT = clamp(ps.cosmos.tone * 0.01f, 0.0f, 1.0f);
    }
    // 1.67 City (NebulaCity.h; the stage and cityTick() are skipped while CITY is off and silent). Cosmos Key sets
    // how much of the hum sits on the root and how often an event lands on key notes.
    layers_.city().onT = ps.city.on;
    layers_.city().levelT = clamp(ps.city.level * 0.01f, 0.0f, 1.0f) * live_.mute(6);   // Mute City
    layers_.city().scene = clamp(ps.city.scene, 0, City::kBeds - 1);
    layers_.city().toneT = clamp(ps.city.tone * 0.01f, 0.0f, 1.0f);
    layers_.city().rate = clamp(ps.city.evtRate * 0.01f, 0.0f, 1.0f);
    layers_.city().mix = clamp(ps.city.evtMix * 0.01f, 0.0f, 1.0f);
    layers_.city().distT = clamp(ps.city.dist * 0.01f, 0.0f, 1.0f);
    layers_.city().widthT = clamp(ps.city.width * 0.01f, 0.0f, 1.0f);
    layers_.city().keyAmt = clamp(ps.cosmos.key * 0.01f, 0.0f, 1.0f);
    // 1.64 Endless + Satellite (NebulaSky.h; the layers and skyTick() are skipped while both are 0 and silent).
    // Mute Stars mutes the Satellite too (both live on the STARS page).
    layers_.sky().endT = clamp(ps.sky.endless * 0.01f, 0.0f, 1.0f);
    layers_.sky().endFall = ps.sky.endDir == 1;
    layers_.sky().endSec = clamp(ps.sky.endTime, 4.0f, 120.0f);
    layers_.sky().endScale = ps.sky.endMode == 1;
    layers_.sky().satT = clamp(ps.sky.satellite * 0.01f, 0.0f, 1.0f) * live_.mute(1);
    layers_.sky().satPace = clamp(ps.sky.satPace, 1.0f, 30.0f);
    layers_.sky().satGlide = clamp(ps.sky.satGlide * 0.01f, 0.0f, 1.0f);
    layers_.sky().satRange = clamp(ps.sky.satRange, 0, 2) + 1;
    // 1.65 brass voice. Sub Shape (render()); the filter envelope, Vel Bright and Key Track (controlTick(): every
    // voice's own cutoff only while one of them is set, else the shared 1.64 coefficients); VLFO Delay
    // (updateVoiceControl()). Envelope steps per control tick: attack linear (Flt Env Atk), fall exponential to
    // Sus (time constant Fall / 3: there by Fall), the Bite overshoot falls with a 40 ms time constant.
    {
        subShape_ = clamp(ps.osc.subShape, 0, 1);
        fenvAmt_ = clamp(ps.fenv.amt, -5.0f, 5.0f);
        fenvSus_ = clamp(ps.fenv.sus * 0.01f, 0.0f, 1.0f);
        fenvBite_ = clamp(ps.fenv.bite * 0.01f, 0.0f, 1.0f);
        velBright_ = clamp(ps.fenv.velBright * 0.01f, 0.0f, 1.0f);
        keyTrack_ = clamp(ps.fenv.keyTrack * 0.01f, 0.0f, 1.0f);
        fenvOn_ = fenvAmt_ != 0.0f || velBright_ != 0.0f || keyTrack_ != 0.0f;
        const float tick = (float)kChunk / sr_;   // seconds per control tick
        fenvAtkStep_ = std::min(1.0f, tick / (clamp(ps.fenv.atk, 1.0f, 20000.0f) * 0.001f));
        fenvFallCoef_ = std::exp(-3.0f * tick / (clamp(ps.fenv.fall, 10.0f, 20000.0f) * 0.001f));
        fenvBiteCoef_ = std::exp(-tick / 0.040f);
        vlfoDelayTicks_ = clamp(ps.fenv.vlfoDelay, 0.0f, 2.0f) / tick;
    }

    applyMacros(ctx ? ctx->numFrames : 0);
    // 1.65 POWER (Express; 1.68: any route): the drive and ensemble share of the gesture (the cutoff / level / detune
    // share is in modTick()), from the value the last control tick left. 0 = nothing touched.
    if (powerCur_ != 0.0f)
    {
        fxc_.drive = clamp(fxc_.drive + 0.30f * powerCur_, 0.0f, 1.0f);
        fxc_.ensMix = clamp(fxc_.ensMix + 0.35f * powerCur_, 0.0f, 1.0f);
    }

    // Movement: LFO rates/shapes, matrix slots, Gravity, Flyby settings.
    for (int i = 0; i < Move::kLfos; ++i)
    {
        modShape_[i] = clamp(ps.mod.lfoShape[i], 0, 5);
        lfoSync_[i] = ps.mod.lfoSync[i];
        if (!lfoSync_[i])
        {
            const float hz = clamp(ps.mod.lfoRate[i], 0.002f, 5.0f);
            modInc_[i] = (double)hz * (double)kChunk / (double)sr_;
            modEdge_[i] = hz * 0.05f;   // ~50 ms soft edges
        }
        else
        {
            // 1.13: one cycle = LFO Div of the MPC tempo (120 BPM if none). While the transport
            // plays, modTick() locks the phase to the song position; stopped, it runs on at
            // this rate from where it is.
            lfoBeats_[i] = kLfoDivBeats[clamp(ps.mod.lfoDiv[i], 0, kLfoDivs - 1)];
            const double hz = bpm / 60.0 / lfoBeats_[i];
            modInc_[i] = hz * (double)kChunk / (double)sr_;
            modEdge_[i] = (float)hz * 0.05f;
        }
    }
    for (int s = 0; s < Move::kSlots; ++s)
    {
        slotSrc_[s] = clamp(ps.mod.slotSrc[s], 0, Move::kSources - 1);
        slotDst_[s] = clamp(ps.mod.slotDst[s], 0, Move::kNumDest - 1);
        slotAmt_[s] = clamp(ps.mod.slotAmt[s] * 0.01f, -1.0f, 1.0f);
    }
    // 1.76: an example is heard as it is whatever Morph does (Morph would fade a route its target does not have).
    if (const int ex = ps.mod.exSlot; ex >= 1 && ex <= kExSlots)
    {
        const int l = ps.mod.exLfo;
        slotAmt_[ex - 1] = clamp(ps.mod.exAmt * 0.01f, -1.0f, 1.0f);
        if (!lfoSync_[l])
        {
            const float hz = clamp(ps.mod.exRate, 0.002f, 5.0f);
            modInc_[l] = (double)hz * (double)kChunk / (double)sr_;
            modEdge_[l] = hz * 0.05f;
        }
    }
    // 1.57 XY pad positions (sources 12 / 13), glided in modTick().
    xyT_[0] = clamp(ps.mod.xyX * 0.01f, 0.0f, 1.0f);
    xyT_[1] = clamp(ps.mod.xyY * 0.01f, 0.0f, 1.0f);
    // 1.41 binaural space.
    {
        const bool on = ps.bin.on;
        if (on && !binOn_) bin_.enable();
        binOn_ = on;
        binDepth_ = clamp(ps.bin.depth * 0.01f, 0.0f, 1.0f);
    }
    // 1.39 chord progression settings (the clock runs in progTick()).
    {
        const int pat = chords || isBed_ ? 0 : clamp(ps.prog.pat, 0, 8);   // 1.74: with DUO the chords are played
        if (pat != progPat_) { progStep_ = -1; if (pat != 0 && progPat_ == 0 && !starSong_) progPos_ = 0.0; }
        progPat_ = pat;
        progDia_ = ps.prog.mode == 1;   // 1.42
        static const int kBars[4] = {1, 2, 4, 8};
        progBars_ = kBars[clamp(ps.prog.bars, 0, 3)];
        const double bpb = beatsPerBar_ > 0.0 ? beatsPerBar_ : 4.0;
        progStepPerChunk_ = (double)kChunk * bpm / (60.0 * (double)sr_ * bpb * (double)progBars_);
        const float g = clamp(ps.prog.glide, 10.0f, 8000.0f) * 0.001f;
        progCoef_ = 1.0f - std::exp(-(float)kChunk / (sr_ * g / 3.0f));   // ~95 % of the way in Prog Glide
    }
    // 1.61 rhythm settings (NebulaRhythm.h): the grid (Step Div, Steps, Swing, Step Chance, Human, the 16
    // levels), the Euclid layers and the Steps source (rhythmTick()), the Strum upgrades (strumTick()).
    // The Step Gate / Duck amounts are in the bus group of the snapshot (read again after the block's events).
    {
        rhyBeats_ = std::max(0.01f, divisionBeats(ps.rhythm.stepDiv));
        rhy_.steps = clamp(ps.rhythm.steps, 1, Rhythm::kMaxSteps);
        rhy_.swingO = 2.0 * (double)clamp(ps.rhythm.swing * 0.01f, 0.5f, 0.75f) - 1.0;
        rhy_.chance = clamp(ps.rhythm.chance * 0.01f, 0.0f, 1.0f);
        rhy_.human = clamp(ps.rhythm.human * 0.01f, 0.0f, 1.0f);
        rhy_.seed = Stars::seed(evo_.varSeed) ^ 0x52485954u;   // "RHYT"
        for (int k = 0; k < Rhythm::kMaxSteps; ++k) rhy_.lvl[k] = clamp(ps.rhythm.lvl[k] * 0.01f, 0.0f, 1.0f);
        eucStars_ = clamp(ps.rhythm.eucStars, 0, 16);
        eucDrops_ = clamp(ps.rhythm.eucDrops, 0, 16);
        eucSparks_ = clamp(ps.rhythm.eucSparks, 0, 16);
        eucRot_ = clamp(ps.rhythm.eucRotate, 0, 15);
        bool sq = false;
        for (int s = 0; s < Move::kSlots; ++s)
            sq = sq || (slotSrc_[s] == Move::kSrcSteps && slotAmt_[s] != 0.0f && slotDst_[s] != 0);
        if (!sq) { seqVal_ = seqT_ = 0.0f; seqK_ = INT64_MIN; }
        seqOn_ = sq;
        seqGlide_ = clamp(ps.rhythm.seqGlide * 0.01f, 0.0f, 1.0f);
        eucPulsar_ = ps.cosmos.on && ps.cosmos.pulsar > 0.0f ? clamp(ps.rhythm.eucPulsar, 0, 16) : 0;   // 1.62
        rhyTickOn_ = eucStars_ != 0 || eucDrops_ != 0 || eucSparks_ != 0 || eucPulsar_ != 0 || sq;
        if (!rhyTickOn_) rhyFire_ = false;
        arpPat_ = clamp(ps.rhythm.arpPat, 0, 5);
        ratchet_ = clamp(ps.rhythm.ratchet * 0.01f, 0.0f, 1.0f);
        arpChance_ = clamp(ps.rhythm.arpChance * 0.01f, 0.0f, 1.0f);
        accent_ = clamp(ps.rhythm.accent * 0.01f, 0.0f, 1.0f);
        arpExt_ = arpPat_ != 0 || ratchet_ > 0.0f || arpChance_ < 1.0f || accent_ > 0.0f || rhy_.human > 0.0f;
    }
    // 1.37 sources: which ones a route uses, and their rates.
    {
        bool ch = false, wk = false, fl = false, vl = false;
        float vp = 0.0f;
        for (int s = 0; s < Move::kSlots; ++s)
        {
            if (slotSrc_[s] == 0 || slotAmt_[s] == 0.0f || slotDst_[s] == 0) continue;
            ch = ch || slotSrc_[s] == Move::kSrcChaos; wk = wk || slotSrc_[s] == Move::kSrcWalk;
            fl = fl || slotSrc_[s] == Move::kSrcFollow; vl = vl || slotSrc_[s] == Move::kSrcVlfo;
            if (slotSrc_[s] == Move::kSrcVlfo && slotDst_[s] == Move::kPitch) vp += slotAmt_[s];
        }
        chaosOn_ = ch; walkOn_ = wk; vlfoOn_ = vl;
        // 1.64 Tide: only while a route uses it (else it rests at 0 and its phase at the start).
        bool td = false;
        for (int s = 0; s < Move::kSlots; ++s)
            td = td || (slotSrc_[s] == Move::kSrcTide && slotAmt_[s] != 0.0f && slotDst_[s] != 0);
        if (!td) { tidePh_ = 0.0; tideVal_ = 0.0f; }
        tideOn_ = td;
        {
            static const int kTideBarN[7] = {0, 8, 16, 32, 64, 128, 256};
            const int tb = kTideBarN[clamp(ps.mod.tideBars, 0, 6)];
            const double bpb = beatsPerBar_ > 0.0 ? beatsPerBar_ : 4.0;
            tideSync_ = tb != 0;
            tideBeats_ = (double)std::max(1, tb) * bpb;
            const double sec = tideSync_ ? tideBeats_ * 60.0 / bpm : 60.0 * (double)clamp(ps.mod.tideTime, 1.0f, 60.0f);
            tideInc_ = (double)kChunk / ((double)sr_ * sec);
        }
        if (fl && !followOn_) followAcc_ = 0.0f;
        followOn_ = fl;
        if (!fl) follow_ = 0.0f;
        if (!wk) walk_ = walkS_ = 0.0f;
        vlfoPitchT_ = vp;
        const double chunkSec = (double)kChunk / (double)sr_;
        chaosDt_ = 0.5 * 0.4 * (double)clamp(ps.mod.chaosRate, 0.01f, 5.0f) * chunkSec;   // 2 Heun steps per chunk
        const float wr = clamp(ps.mod.walkRate, 0.01f, 5.0f);
        walkStep_ = 1.7f * std::sqrt(wr * (float)chunkSec);
        walkCoef_ = 1.0f - std::exp(-6.2832f * wr * 2.0f * (float)chunkSec);
        const float ft = clamp(ps.mod.followTime, 10.0f, 3000.0f) * 0.001f;
        followRel_ = 1.0f - std::exp(-(float)chunkSec / ft);
        followAtk_ = 1.0f - std::exp(-(float)chunkSec / (0.25f * ft));
        followShift_ = (clamp(ps.mod.followGain, 0.0f, 100.0f) - 50.0f) * 0.4f;   // +-20 dB
        vlfoInc_ = (double)clamp(ps.mod.vlfoRate, 0.02f, 10.0f) * chunkSec;
        vlfoShape_ = clamp(ps.mod.vlfoShape, 0, 1);
    }
    gravity_ = clamp(ps.mod.gravity * 0.01f, 0.0f, 1.0f);
    gravInc_ = (double)kChunk / ((double)clamp(ps.mod.gravRate, 5.0f, 300.0f) * (double)sr_);
    flySrc_ = clamp(ps.mod.flySrc, 0, 2);
    flyNote_ = clamp(ps.mod.flyNote, 0, 127);

    // Express (1.7): routes and smoothing of pad pressure / mod wheel.
    // 1.65: POWER (Move::kPower, 41) from pressure / the wheel goes to exPow_ (unslewed, as in 1.65) and the route
    // itself to Off, so everything that reads exDst_ / exAmt_ sees what it saw in 1.64. 1.68: a mod slot or macro
    // routed to POWER sums into modCur_[kPower] like any destination; modTick() adds that to the gesture.
    for (int r = 0; r < 4; ++r)
    {
        const int d = clamp(ps.mod.exDst[r], 0, (int)Move::kNumDest - 1);
        const float a = clamp(ps.mod.exDepth[r] * 0.01f, -1.0f, 1.0f);
        exPow_[r] = d == Move::kPower ? a : 0.0f;
        exDst_[r] = d == Move::kPower ? 0 : d;
        exAmt_[r] = d == Move::kPower ? 0.0f : a;
    }
    // 1.38 macros: value and routes (a route counts only with a destination and a depth).
    macroOn_ = false;
    for (int m = 0; m < 4; ++m)
    {
        macroVal_[m] = clamp(ps.mod.macro[m] * 0.01f, 0.0f, 1.0f);
        for (int r = 0; r < 3; ++r)
        {
            macroDst_[m][r] = clamp(ps.mod.macDst[m][r], 0, Move::kNumDest - 1);
            macroAmt_[m][r] = clamp(ps.mod.macAmt[m][r] * 0.01f, -1.0f, 1.0f);
            if (macroDst_[m][r] == 0) macroAmt_[m][r] = 0.0f;
            macroOn_ = macroOn_ || macroAmt_[m][r] != 0.0f;
        }
    }
    // 1.19: a route to Grain Mix / Str Mix runs that stage even at Mix 0 (the route opens it).
    {
        bool gm = false, sm = false;
        for (int s = 0; s < Move::kSlots; ++s)
            if (slotSrc_[s] != 0 && slotAmt_[s] != 0.0f)
            { gm = gm || slotDst_[s] == Move::kGrainMix; sm = sm || slotDst_[s] == Move::kStrMix; }
        for (int r = 0; r < 4; ++r)
            if (exAmt_[r] != 0.0f)
            { gm = gm || exDst_[r] == Move::kGrainMix; sm = sm || exDst_[r] == Move::kStrMix; }
        for (int m = 0; m < 4; ++m)   // 1.38
            for (int r = 0; r < 3; ++r)
                if (macroAmt_[m][r] != 0.0f)
                { gm = gm || macroDst_[m][r] == Move::kGrainMix; sm = sm || macroDst_[m][r] == Move::kStrMix; }
        layers_.grain().modOn = gm; layers_.strings().modOn = sm;
    }
    // 1.36: routes to the Colour / Texture / Water / Pulse / Strum destinations. The knob values are
    // kept as bases; applyExtMod() adds the slewed route values (here and after every modTick(), so
    // the stages, which latch their targets on the 32 / 128 grid, see the same values whatever the
    // block size). No route = nothing touched (bit-exact 1.35). A route to a mix opens its stage at 0.
    {
        bool ext = false, pl = false, col = false, e155 = false, e168 = false, e169 = false, pul = false;
        auto see = [&](int d)
        {
            if (d == Move::kPower || d == Move::kVolume) return;   // 1.68: POWER is played in modTick() / above, never here
            ext = true; pl = pl || d == Move::kPulse; col = col || d <= Move::kResoMix;
            e155 = e155 || (d >= Move::kFirst155Dest && d < Move::kPower);          // 1.55
            e168 = e168 || (d >= Move::kFirst168Dest && d < Move::kFirst169Dest);   // 1.68
            e169 = e169 || (d >= Move::kFirst169Dest && d < Move::kVolume);                                 // 1.69
            pul = pul || d == Move::kPulsarD;
        };
        for (int s = 0; s < Move::kSlots; ++s)
            if (slotSrc_[s] != 0 && slotAmt_[s] != 0.0f && slotDst_[s] >= Move::kFirstExtDest) see(slotDst_[s]);
        for (int r = 0; r < 4; ++r)
            if (exAmt_[r] != 0.0f && exDst_[r] >= Move::kFirstExtDest) see(exDst_[r]);
        for (int m = 0; m < 4; ++m)   // 1.38
            for (int r = 0; r < 3; ++r)
                if (macroAmt_[m][r] != 0.0f && macroDst_[m][r] >= Move::kFirstExtDest) see(macroDst_[m][r]);
        extMod_ = ext; pulseExt_ = pl; layers_.colour().modOn = col;
        ext155_ = e155;
        ext168_ = e168;
        ext169_ = e169;
        // 1.69: a Pulsar route plays the Euc Pulsar pattern even while the Pulsar knob is at 0 (as the knob would).
        if (pul && eucPulsar_ == 0 && ps.cosmos.on)
        {
            eucPulsar_ = clamp(ps.rhythm.eucPulsar, 0, 16);
            rhyTickOn_ = rhyTickOn_ || eucPulsar_ != 0;
        }
        if (ext)
        {
            extBase_[3] = tex_.mixT; extBase_[4] = tex_.scanT; extBase_[5] = layers_.water().levelT; extBase_[6] = strumAmtT_;
            if (e155)   // 1.55: the values just read, as the bases of apply155()
            {
                Base155& b = b155_;
                b.xfm = xfmT_; b.xfmTone = xfmTone_; b.sub1 = subh1T_; b.sub2 = subh2T_;
                b.div1 = subh1Div_; b.div2 = subh2Div_;
                b.sus = ampSus_; b.ac = atkCurve_; b.rc = relCurve_;
                b.m1 = fltT_.m1; b.m2 = fltT_.m2; b.route = clamp(ps.filter.route, 0, 1);
                b.f2oct = flt2Oct_; b.fm = fltFmT_; b.bl = fxc_.shimBlend; b.shMode = fxc_.shimMode;
            }
            if (e168)   // 1.68: the values just read (after the moods and POWER), as the bases of apply168()
            {
                Base168& b = b168_;
                b.atk = ampAtk_; b.rel = ampRel_; b.fatk = clamp(ps.fenv.atk, 1.0f, 20000.0f);
                b.drive = fxc_.drive; b.city = layers_.city().levelT; b.rate = layers_.city().rate; b.dist = layers_.city().distT;
            }
            if (e169)   // 1.69: the Cosmos values just read (Cosmos Level already muted), as the bases of apply169()
            {
                Base169& b = b169_;
                b.lvl = layers_.cosmos().levelT; b.whis = layers_.cosmos().whis; b.chorus = layers_.cosmos().chorus; b.pulsar = layers_.cosmos().pulsar;
                b.hiss = layers_.cosmos().hiss; b.stat = layers_.cosmos().stat; b.tone = layers_.cosmos().toneT;
            }
            applyExtMod();
        }
    }
    exCoef_ = 1.0f - std::exp(-(float)kChunk / (clamp(ps.mod.prsGlide, 10.0f, 3000.0f) * 0.001f * sr_));
    prsCurve_ = clamp(ps.mod.prsCurve, 0, 2);

    // Constellation.
    starOn_ = ps.stars.on;
    starLvlT_ = clamp(ps.stars.level * 0.01f, 0.0f, 1.0f) * kStarGain * live_.mute(1);   // 1.60 Mute Stars
    starDens_ = clamp(ps.stars.dens * 0.01f, 0.0f, 1.0f);
    starLen_ = clamp(ps.stars.len, 0.2f, 12.0f);
    starSync_ = ps.stars.sync == 1;
    starBeats_ = (double)divisionBeats(clamp(ps.stars.div, 0, 16));
    starSec_ = starSync_ ? starBeats_ * 60.0 / bpm : (double)clamp(ps.stars.rate, 0.25f, 30.0f);
    starChord_ = ps.stars.mode == 1;
    starRange_ = clamp(ps.stars.range, 1, 4);
    starOct_ = clamp(ps.stars.oct, -2, 2);
    starTone_ = clamp(ps.stars.tone * 0.01f, 0.0f, 1.0f);
    starWidth_ = clamp(ps.stars.width * 0.01f, 0.0f, 1.0f);

    // Orbit: evolution clock from the song position while the transport plays.
    static const int kBars[8] = {4, 8, 12, 16, 24, 32, 48, 64};
    orbitBars_ = kBars[clamp(ps.evo.orbitLen, 0, 7)];
    orbitK_ = (int)std::lround((double)orbitBars_ * 2.0 / (double)segLen);   // 2 s = one 4/4 bar at 120 BPM
    if (orbitK_ < 2) orbitK_ = 2;
    bool orbit = false;
    if (ctx)
    {
        const mpc::Transport& tr = ctx->transport;
        orbit = ps.evo.orbit && tr.valid && tr.playing && tr.ppqValid;
        starSong_ = tr.valid && tr.playing && tr.ppqValid;
        blockPpq_ = tr.ppqPos;
        ppqPerSample_ = bpm / 60.0 / (double)sr_;
        const int num = tr.timeSigNumerator > 0 ? tr.timeSigNumerator : 4;
        const int den = tr.timeSigDenominator > 0 ? tr.timeSigDenominator : 4;
        beatsPerBar_ = (double)num * 4.0 / (double)den;
    }
    // 1.13 Orbit Sync: one evolution segment = Orbit Div bars of the tempo instead of Evo Speed;
    // with Orbit on, a whole number of segments per orbit (at least 2, like the free orbit).
    if (ps.evo.orbSync)
    {
        const double bars = (double)kOrbDivBars[clamp(ps.evo.orbDiv, 0, kOrbDivs - 1)];
        evoStep_ = (double)kChunk * bpm / (60.0 * bars * beatsPerBar_ * (double)sr_);
        orbitK_ = (int)std::lround((double)orbitBars_ / bars);
        if (orbitK_ < 2) orbitK_ = 2;
    }
    if (orbit != orbitActive_) forceGlide_ = true;
    orbitActive_ = orbit;

    // 1.53 Black Hole: its settings, and the values it acts on as read above (bhApply() works from
    // these, at every control tick). While it is applied the block starts from them again here.
    bhKnob_ = clamp(ps.bh.horizon * 0.01f, 0.0f, 1.0f);
    bhRed_ = isBed_ ? 0.0f : clamp(ps.bh.redshift, -12.0f, 0.0f);   // 1.74: the BED stays in tune
    bhFall_ = clamp(ps.bh.fallTime, 5.0f, 60.0f);
    bhSparks_ = clamp(ps.bh.sparks * 0.01f, 0.0f, 1.0f);   // 1.59
    {
        BhBase& b = bhBase_;
        b.det = det_; b.spr = spr_; b.lfoInc = lfoInc_; b.cutLog = cutLogBase_; b.air = fxc_.airDb;
        b.revDamp = fxc_.revDamp; b.revMix = fxc_.revMix; b.dly = fxc_.dlyTarget;
        b.grainSpread = layers_.grain().spreadT; b.grainSpray = layers_.grain().sprayT;
        b.evoStep = evoStep_; b.grav = gravInc_; b.vlfo = vlfoInc_; b.starSec = starSec_;
        for (int i = 0; i < Move::kLfos; ++i) b.modInc[i] = modInc_[i];
        b.spec = fxc_.specOn;
    }
    if (bhOn_) bhApply();

    for (auto& v : voices_) setEnv(v, v.fadeRel ? holdFade_ : ampRel_);
}

// Mood macros on top of the values readParams() just read. The macros glide (~60 ms, per
// block; snapped in reset()). Each one is skipped at its neutral value, so a program that
// leaves them at default renders bit-identically to Phase 3.
inline void Nebula::applyMacros(int frames)
{
    const ParamSnapshot& ps = snap_;
    const float t[4] = {ps.mood.drone * 0.01f, ps.mood.space * 0.01f, ps.mood.dream * 0.01f, ps.mood.memory * 0.01f};
    const float k = frames > 0 ? 1.0f - std::exp(-(float)frames / (0.06f * sr_)) : 1.0f;
    bool settled = true;
    for (int i = 0; i < 4; ++i)
    {
        const float tt = clamp(t[i], 0.0f, 1.0f);
        macro_[i] += k * (tt - macro_[i]);
        if (std::fabs(tt - macro_[i]) < 1.0e-4f) macro_[i] = tt;
        settled = settled && macro_[i] == tt;
    }
    // 1.50.3: the FX mix gains keep the 1.13.2 rule (small moves at once) until the macros have
    // settled after a reset / program change, one block after they reach their targets.
    if (frames > 0)
    {
        if (macroSettledPrev_) fxc_.mixLegacy = false;
        macroSettledPrev_ = settled;
    }
    const float dn = (macro_[0] - 0.5f) * 2.0f, sp = (macro_[1] - 0.5f) * 2.0f;
    const float dr = macro_[2], me = macro_[3];
    if (dn != 0.0f)   // DRONE: body and length
    {
        subT_ = clamp(subT_ * (1.0f + 0.8f * dn), 0.0f, 0.8f);
        chordLvlT_ = clamp(chordLvlT_ * (1.0f + 0.5f * dn), 0.0f, 1.0f);
        noiseBase_ *= 1.0f + 0.5f * dn;
        holdFade_ = clamp(holdFade_ * std::exp2(dn), 100.0f, 30000.0f);
        ampRel_ = clamp(ampRel_ * std::exp2(0.5f * dn), 10.0f, 30000.0f);
        fxc_.lowCut = clamp(fxc_.lowCut * std::exp2(-0.6f * dn), 20.0f, 200.0f);
    }
    if (sp != 0.0f)   // SPACE: reverb / delay amount and size, width
    {
        fxc_.revMix = clamp(fxc_.revMix + 0.3f * sp, 0.0f, 1.0f);
        fxc_.revSize = clamp(fxc_.revSize + 0.3f * sp, 0.0f, 1.0f);
        fxc_.revPre = clamp(fxc_.revPre * (1.0f + 0.6f * sp), 0.0f, 250.0f);
        fxc_.dlyMix = clamp(fxc_.dlyMix * (1.0f + sp), 0.0f, 1.0f);
        spr_ = clamp(spr_ + 0.15f * sp, 0.0f, 1.0f);
    }
    if (dr != 0.0f)   // DREAM: wide, floating, open
    {
        spr_ = clamp(spr_ + 0.35f * dr, 0.0f, 1.0f);
        det_ = clamp(det_ * (1.0f + 0.6f * dr), 0.0f, 50.0f);
        wow_ += 0.12f * dr;
        fxc_.ensMix = clamp(fxc_.ensMix + 0.35f * dr, 0.0f, 1.0f);
        ensDepthBase_ = clamp(ensDepthBase_ + 0.25f * dr, 0.0f, 1.0f);
        fxc_.revSize = clamp(fxc_.revSize + 0.25f * dr, 0.0f, 1.0f);
        fxc_.revPre = clamp(fxc_.revPre + 40.0f * dr, 0.0f, 250.0f);
        bloomBase_ = clamp(bloomBase_ + 0.35f * dr, 0.0f, 1.0f);
        fxc_.airDb += 2.5f * dr;
        cutLogBase_ += 0.3f * dr;
    }
    if (me != 0.0f)   // MEMORY: dark, warm, worn
    {
        cutLogBase_ -= 1.4f * me;
        fxc_.drive = clamp(fxc_.drive + 0.45f * me, 0.0f, 1.0f);
        wow_ += 0.3f * me;
        drift_ += 0.25f * me;
        fxc_.revDamp = clamp(fxc_.revDamp + 0.45f * me, 0.0f, 1.0f);
        shimBase_ *= 1.0f - 0.6f * me;
        fxc_.airDb -= 4.0f * me;
        fxc_.dlyTone = clamp(fxc_.dlyTone * (1.0f - 0.5f * me), 500.0f, 12000.0f);
    }
    wow_ = clamp(wow_, 0.0f, 1.3f);
    drift_ = clamp(drift_, 0.0f, 1.3f);
    cutLogBase_ = clamp(cutLogBase_, 5.3f, 14.2f);
    dust_ = me;
}

// Unison layout: detune ratios and pan/level gains per slot (on the 128-sample grid).
inline void Nebula::layoutUnison()
{
    const float dep = depth_, harm = depth_ * (1.0f - stab_), mov = depth_ * movement_;
    const float det = det_ * std::exp2(lane_[4] * harm) * modDetMul_;
    const float spr = clamp(spr_ + lane_[6] * 0.5f * mov, 0.0f, 1.0f);
    const float bal = lane_[3] * 0.35f * dep;
    // Layer (mod matrix): equal-power crossfade osc1 <-> osc2 on top of the evolved balance.
    const float lay = clamp(modCur_[Move::kLayer], -1.0f, 1.0f);
    const float l1 = lvl1_ * (1.0f + bal) * std::sqrt(1.0f - lay), l2 = lvl2_ * (1.0f - bal) * std::sqrt(1.0f + lay);
    const float norm = 1.0f / std::sqrt((float)unison_);
    // 1.12.2: the 14 detune ratios only when the detune or the unison count changed.
    const bool newRatios = !uniValid_ || !sameBits(det, uniDet_) || unison_ != uniN_;
    uniValid_ = true; uniDet_ = det; uniN_ = unison_;
    for (int k = 0; k < kMaxUni; ++k)
    {
        const float d = unison_ == 1 ? 0.0f : -1.0f + 2.0f * (float)k / (float)(unison_ - 1);
        if (newRatios)
        {
            uniR1_[k] = std::exp2(d * det / 1200.0f);
            uniR2_[k] = std::exp2(-d * det * 0.83f / 1200.0f);
        }
        const bool on = k < unison_;
        float gl, gr;
        equalPowerPan(clamp(pan1_ + d * spr, -1.0f, 1.0f), gl, gr);
        g1LT_[k] = on ? gl * l1 * norm : 0.0f; g1RT_[k] = on ? gr * l1 * norm : 0.0f;
        equalPowerPan(clamp(pan2_ - d * spr, -1.0f, 1.0f), gl, gr);
        g2LT_[k] = on ? gl * l2 * norm : 0.0f; g2RT_[k] = on ? gr * l2 * norm : 0.0f;
    }
    fxMod_.ens = clamp(ensDepthBase_ + lane_[7] * 0.35f * mov, 0.0f, 1.0f);
    fxMod_.bloom = clamp(bloomBase_ * (1.0f + 0.5f * lane_[7] * mov), 0.0f, 1.0f);
    fxMod_.shim = clamp(shimBase_ * (1.0f + 0.5f * lane_[6] * mov) + modCur_[Move::kShimmer] * 0.6f, 0.0f, 1.0f);
    fxMod_.rev = modCur_[Move::kRevSend];
    fxMod_.fb = modCur_[Move::kDlyFb] * 0.5f;
    fxMod_.vol = modCur_[Move::kVolume];   // 1.76
}

// 1.49 CPU Guard, after every block while it is on (process()): seconds = the block's own process()
// time. The share of the block time it used is smoothed over ~0.25 s (restarted at each step, so it
// measures the current level only); over the budget 0.5 s or more after the last step: one step thinner (skipping a step that would cap nothing in this program); under
// half the budget for guardWait_ (4 s, doubled up to 64 s each time it had to thin again within 10 s
// of a step back): one step back. A new setting starts unthinned. Realtime-safe: a clock read and a
// few floats per block, no allocation, no lock, no I/O.
inline bool Nebula::guardBites(int level) const
{
    int uni = clamp(getInt(kUnison), 1, kMaxUni);
    if (quality_ == kQEco && uni > kEcoUni) uni = kEcoUni;
    const int vox = clamp(getInt(kVoices), 2, kMaxVoices);
    if (!inner_ && two_ != nullptr && (bedSt_.load(std::memory_order_relaxed) == 2 || view_.load(std::memory_order_relaxed) != 0) && two_->guardBites(level)) return true;   // 1.74: the second engine is thinned too
    return kGuardUni[level] < uni || kGuardVox[level] < vox;
}

inline void Nebula::guardUpdate(int setting, double seconds, int frames)
{
    static const float kBudget[4] = {0.0f, 0.60f, 0.40f, 0.25f};
    if (setting != guardSet_)
    {
        guardSet_ = setting; guardLevel_ = 0; guardLoad_ = 0.0f;
        guardT_ = 0.0f; guardSinceDown_ = 1.0e9f; guardWait_ = 4.0f;
    }
    if (setting > 0 && frames > 0)
    {
        const float blockSec = (float)frames / sr_;
        const float load = (float)(seconds * (double)guardScale_) / blockSec;
        // A new level starts a new average (the old level's load must not decide the next step).
        if (guardT_ == 0.0f) guardLoad_ = load;
        else guardLoad_ += std::min(1.0f, blockSec / 0.25f) * (load - guardLoad_);
        guardT_ += blockSec;
        guardSinceDown_ += blockSec;
        const float b = kBudget[setting];
        if (guardLoad_ > b && guardT_ >= 0.5f && guardLevel_ < kGuardMax)
        {
            int lv = guardLevel_ + 1;
            while (lv < kGuardMax && !guardBites(lv)) ++lv;
            if (guardBites(lv))
            {
                if (guardSinceDown_ < 10.0f) guardWait_ = std::min(64.0f, 2.0f * guardWait_);
                guardLevel_ = lv; guardT_ = 0.0f;
            }
        }
        else if (guardLevel_ > 0 && guardLoad_ < 0.5f * b && guardT_ >= guardWait_)
        {
            --guardLevel_; guardT_ = 0.0f; guardSinceDown_ = 0.0f;
        }
        else if (guardLevel_ == 0 && guardT_ >= 60.0f) guardWait_ = 4.0f;   // calm for a minute: forget the back-off
    }
    guardLevelSnap_.store(guardLevel_, std::memory_order_relaxed);
}

// 1.36: the knob values (extBase_, read per block) + the routes' slewed values (modCur_), clamped:
// Tex Mix, Water Level, Strum + 0.6 x mod, Tex Scan + 0.5 x mod (stages that latch on the control
// grid). Pulse: + 0.6 x mod per 32-sample chunk through pulseRing_ (the bus loop reads it). Colour
// (Vowel + 2 x mod, Fmt / Reso Mix + 0.6 x mod) runs in the bus loop too: colourSnapshot() puts its
// routes into the per-tick ring (Colour::Tick).
inline void Nebula::applyExtMod()
{
    const float* m = modCur_;
    tex_.mixT = clamp(extBase_[3] + 0.6f * m[Move::kTexMix] * live_.mute(4), 0.0f, 1.0f);   // 1.60: the base is muted already
    tex_.scanT = clamp(extBase_[4] + 0.5f * m[Move::kTexScan], 0.0f, 1.0f);
    layers_.water().levelT = clamp(extBase_[5] + 0.6f * m[Move::kWaterLvl] * live_.mute(0), 0.0f, 1.0f);
    strumAmtT_ = clamp(extBase_[6] + 0.6f * m[Move::kStrum], 0.0f, 1.0f);
    pulseRing_[(clock_ / (uint64_t)kChunk) & (uint64_t)(kRing - 1)] = 0.6f * m[Move::kPulse];
    if (ext155_) apply155();
    if (ext168_) apply168();
    if (ext169_) apply169();
}

// 1.69: routes to the Cosmos (Cosmos Level, Whistlers, Mag Chorus, Pulsar, Cosmic Hiss, Radio Static, Cosmos Tone),
// on the control grid like apply168(). Only while a route uses one (ext169_): no route = every value exactly as
// readParams() read it (bit-exact 1.68). Each is the knob + 0.6 x the slewed route, clamped 0..1. The stage glides
// its levels and the tone (20 ms) and whistlers / chirps are spawn rates, so nothing steps audibly. A route never
// switches COSMOS on: with COSMOS off the stage is not ticked at all (no cost).
inline void Nebula::apply169()
{
    const float* m = modCur_;
    const Base169& b = b169_;
    auto add = [](float base, float x) { return x == 0.0f ? base : clamp(base + 0.6f * x, 0.0f, 1.0f); };
    layers_.cosmos().levelT = add(b.lvl, m[Move::kCosLvlD] * live_.mute(5));   // the base is muted already
    layers_.cosmos().whis = add(b.whis, m[Move::kWhisD]);
    layers_.cosmos().chorus = add(b.chorus, m[Move::kChorusD]);
    layers_.cosmos().pulsar = add(b.pulsar, m[Move::kPulsarD]);
    layers_.cosmos().hiss = add(b.hiss, m[Move::kHissD]);
    layers_.cosmos().stat = add(b.stat, m[Move::kStaticD]);
    layers_.cosmos().toneT = add(b.tone, m[Move::kCosToneD]);
}

// 1.68: routes to Amp Atk, Amp Rel, FEnv Atk, Drive, City Lvl, Evt Rate and Distance, on the control grid (from
// applyExtMod(), so per block in readParams() and after every modTick()). Only while a route uses one of them
// (ext168_): no route = every value exactly as readParams() read it (bit-exact 1.67).
//   The three times scale by 2^(4 m) (a route at 100 % = x16 / 16), quantised to 1/24 octave so the envelopes are
//   recomputed only on a real step; Amp Atk / Amp Rel reach the voices through setEnv() (a stage already running
//   takes the new rate from where it is), FEnv Atk through the filter envelope's attack step. Clamped to the knobs'
//   own ranges. Drive +0.6 m (Tape Drive, read per block by the bus). City Lvl / Evt Rate / Distance +0.6 m (the
//   stage glides its targets; a City Lvl route never switches CITY on: with CITY off it does nothing).
inline void Nebula::apply168()
{
    const float* m = modCur_;
    const Base168& b = b168_;
    auto scale = [](float base, float x, float lo, float hi)
    {
        if (x == 0.0f) return base;
        const float q = std::round(clamp(x, -1.5f, 1.5f) * 96.0f) * (1.0f / 24.0f);   // octaves, 1/24 steps
        return clamp(base * std::exp2(q), lo, hi);
    };
    const float atk = scale(b.atk, m[Move::kAmpAtk], 1.0f, 20000.0f);
    const float rel = scale(b.rel, m[Move::kAmpRel], 10.0f, 30000.0f);
    if (!sameBits(atk, ampAtk_) || !sameBits(rel, ampRel_))
    {
        ampAtk_ = atk; ampRel_ = rel;
        for (auto& v : voices_) setEnv(v, v.fadeRel ? holdFade_ : ampRel_);
    }
    const float fatk = scale(b.fatk, m[Move::kFenvAtkD], 1.0f, 20000.0f);
    fenvAtkStep_ = std::min(1.0f, ((float)kChunk / sr_) / (fatk * 0.001f));
    fxc_.drive = clamp(b.drive + 0.6f * m[Move::kDriveD], 0.0f, 1.0f);
    layers_.city().levelT = clamp(b.city + 0.6f * m[Move::kCityLvlD] * live_.mute(6), 0.0f, 1.0f);   // the base is muted already
    layers_.city().rate = clamp(b.rate + 0.6f * m[Move::kEvtRateD], 0.0f, 1.0f);
    layers_.city().distT = clamp(b.dist + 0.6f * m[Move::kCityDistD], 0.0f, 1.0f);
}

// 1.55: routes to Cross FM, XFM Tone, Sub1 / Sub2 Lvl, Sub Div, Amp Sus, Atk / Rel Curve, Flt Mode,
// F2 Mode, F2 Offset, Flt FM, Shim Blend and Shim Mode, on the control grid (from applyExtMod(), so per
// block in readParams() and after every modTick()). Only while a route uses one of them (ext155_): no
// route = every value exactly as readParams() read it (bit-exact 1.54). The engines glide what they get:
//   Cross FM (+0.6 per unit), XFM Tone (+0.5), Sub1 / Sub2 Lvl (+60 % of the knob range), Flt FM (+0.6),
//   F2 Offset (+-3 oct), Shim Blend (+0.6): the 1.31-1.34 chunk glides, a route opens a module at 0.
//   Amp Sus (+0.6) and the curves (+-100 %): quantised (0.5 % / 1 %) so the voices' envelopes are
//   recomputed only on a real change; a Sustain moved while a note holds glides there (AmpEnv), the
//   curves shape the next stage. A route never takes Sustain under 2 % (it would end held notes) unless
//   the knob is lower.
//   Stepped (with a hysteresis of a quarter step, so a slow route never chatters between two values):
//   Sub Div moves both subharmonics along /2 /3 /4 /6 /8 /12 /16 (+-3 steps; phase-continuous, the
//   subharmonic keeps its phase, its pitch steps); Flt Mode / F2 Mode step through LP BP HP Notch Comb /
//   Off LP BP HP Notch (+-4 steps, clamped), only once the filter's last crossfade has finished (15 ms
//   crossfade per step, fltTick); Shim Mode through Normal Reverse Swell Both (+-3; Reverse crossfades in
//   50 ms, Blend glides 20 ms).
inline void Nebula::apply155()
{
    const float* m = modCur_;
    const Base155& b = b155_;
    auto hyst = [](int cur, float x) { return std::fabs(x - (float)cur) > 0.75f ? (int)std::lround(x) : cur; };
    xfmT_ = clamp(b.xfm + 0.6f * m[Move::kXfm], 0.0f, 1.0f);
    xfmTone_ = clamp(b.xfmTone + 0.5f * m[Move::kXfmTone], 0.0f, 1.0f);
    subh1T_ = clamp(b.sub1 + 0.3f * m[Move::kSub1Lvl], 0.0f, 0.5f);
    subh2T_ = clamp(b.sub2 + 0.3f * m[Move::kSub2Lvl], 0.0f, 0.5f);
    subStep_ = hyst(subStep_, 3.0f * m[Move::kSubDiv]);
    if (subStep_ == 0) { subh1Div_ = b.div1; subh2Div_ = b.div2; }
    else
    {
        static const int kLad[7] = {2, 3, 4, 6, 8, 12, 16};
        auto shift = [&](int div)
        {
            int p = 0;
            while (p < 6 && kLad[p + 1] <= div) ++p;   // the ladder step at or under the knob's divisor
            return kLad[clamp(p + subStep_, 0, 6)];
        };
        subh1Div_ = shift(b.div1); subh2Div_ = shift(b.div2);
    }
    // Envelope: quantised, and the voices' envelopes recomputed only when a value really changed.
    {
        const float ms = m[Move::kEnvSus], ma = m[Move::kAtkCrv], mr = m[Move::kRelCrv];
        const float sus = ms == 0.0f ? b.sus
            : clamp(std::round(clamp(b.sus + 0.6f * ms, std::min(b.sus, 0.02f), 1.0f) * 200.0f) * 0.005f, std::min(b.sus, 0.02f), 1.0f);
        const float ac = ma == 0.0f ? b.ac : std::round(clamp(b.ac + ma, -1.0f, 1.0f) * 100.0f) * 0.01f;
        const float rc = mr == 0.0f ? b.rc : std::round(clamp(b.rc + mr, -1.0f, 1.0f) * 100.0f) * 0.01f;
        if (!sameBits(sus, ampSus_) || !sameBits(ac, atkCurve_) || !sameBits(rc, relCurve_))
        {
            ampSus_ = sus; atkCurve_ = ac; relCurve_ = rc;
            for (auto& v : voices_) setEnv(v, v.fadeRel ? holdFade_ : ampRel_);
        }
    }
    // Filter: a new step only once the last config crossfade has finished.
    if (fltFade1_ >= 1.0f)
    {
        f1Step_ = hyst(f1Step_, 4.0f * m[Move::kFlt1Mode]);
        f2Step_ = hyst(f2Step_, 4.0f * m[Move::kFlt2Md]);
    }
    // 1.65: LP24 Warm (5) steps like LP (0): a route up moves it to BP / HP / Notch / Comb, down stays Warm.
    fltT_.m1 = b.m1 == 5 ? (f1Step_ <= 0 ? 5 : clamp(f1Step_, 0, 4)) : clamp(b.m1 + f1Step_, 0, 4);
    fltT_.m2 = clamp(b.m2 + f2Step_, 0, 4);
    fltT_.route = fltT_.m2 != 0 ? b.route : 0;
    flt2Oct_ = clamp(b.f2oct + 3.0f * m[Move::kFlt2Ofs], -4.0f, 4.0f);
    fltFmT_ = clamp(b.fm + 0.6f * m[Move::kFltFmD], 0.0f, 1.0f);
    fxc_.shimBlend = clamp(b.bl + 0.6f * m[Move::kShimBl], 0.0f, 1.0f);
    shStep_ = hyst(shStep_, 3.0f * m[Move::kShimMd]);
    fxc_.shimMode = clamp(b.shMode + shStep_, 0, 3);
}

// ---- 1.53 Black Hole ----------------------------------------------------------------------
// The effective horizon, once per 32-sample chunk (controlTick, after modTick: a route to Horizon
// is in modCur_): Horizon (knob) + the mod routes, then COLLAPSE pulls it to 100 % (Fall Time,
// smoothstep) and a second press bounces it back to that value (the "white hole": out fast, settling,
// in Fall Time / 6, at least 1.5 s; a few sparks fly out). The result glides ~0.1 s, the redshift
// ~0.3 s. While it is 0 and nothing of it is left (layers silent, pitch back at 0) nothing runs and
// every value is readParams()'s own: Horizon 0 = the 1.52 sound bit for bit.
inline void Nebula::bhTick(bool advance)
{
    const float dt = (float)kChunk / sr_;
    int st = bhState_;
    if (bhPress_)
    {
        bhPress_ = false;
        if (st == kBhIdle || st == kBhBounce) { st = kBhFall; bhC0_ = bhC_; bhP_ = 0.0f; }
        else
        {
            st = kBhBounce; bhC0_ = bhC_; bhP_ = 0.0f;
            // White hole: what fell in comes out again, a burst of sparks (1.59: ceil(3 x Sparks), none at 0).
            if (advance && bhH_ > 0.3f && bhSparks_ > 0.0f)
            {
                const int64_t k = (int64_t)(clock_ / (uint64_t)kChunk);
                const int nb = bhSparks_ >= 1.0f ? 3 : std::min(3, (int)std::ceil(3.0f * bhSparks_ - 1.0e-4f));
                const float lv = 0.8f + 0.2f * bhSparks_;
                for (int j = 0; j < nb; ++j) bhSpark(k * 4 + j, 0.75f - 0.15f * (float)j, lv);
            }
        }
    }
    if (advance)
    {
        if (st == kBhFall)
        {
            bhP_ += dt / bhFall_;
            if (bhP_ >= 1.0f) { bhP_ = 1.0f; st = kBhInside; }
            const float e = bhP_ * bhP_ * (3.0f - 2.0f * bhP_);
            bhC_ = bhC0_ + (1.0f - bhC0_) * e;
        }
        else if (st == kBhBounce)
        {
            bhP_ += dt / std::max(1.5f, bhFall_ / 6.0f);
            if (bhP_ >= 1.0f) { bhP_ = 1.0f; st = kBhIdle; }
            const float q = 1.0f - bhP_;
            bhC_ = bhC0_ * q * q;
        }
        else if (st == kBhInside) bhC_ = 1.0f;
        else bhC_ = 0.0f;
    }
    else if (st == kBhIdle) bhC_ = 0.0f;
    if (st != bhState_)
    {
        bhState_ = st;
        bhStateSnap_.store(st, std::memory_order_relaxed);
        if (advance) requestDisplayUpdate();   // the COLLAPSE text changed (Falling / Inside / Bounce / Fall in)
    }
    const float base = clamp(bhKnob_ + modCur_[Move::kHorizon], 0.0f, 1.0f);
    const float t = base + (1.0f - base) * bhC_;
    if (advance)
    {
        bhH_ += bhCoef_ * (t - bhH_);
        if (std::fabs(t - bhH_) < 1.0e-5f) bhH_ = t;
    }
    else bhH_ = t;
    const float h = bhH_;
    const float rs = h * h * (3.0f - 2.0f * h);
    const float centsT = h > 0.0f ? bhRed_ * 100.0f * rs : 0.0f;
    if (bhCents_ != centsT)
    {
        bhCents_ = advance ? bhCents_ + bhCentsCoef_ * (centsT - bhCents_) : centsT;
        if (std::fabs(centsT - bhCents_) < 0.01f) bhCents_ = centsT;
    }
    layers_.strings().shiftT = bhCents_;   // the strings glide with it (latched on their 128 grid)
    if (h == 0.0f && bhCents_ == 0.0f && st == kBhIdle && !layers_.blackHole().needsRun())
    {
        if (bhOn_) { bhApply(); bhOn_ = false; bhSpec_ = false; }   // h = 0: every value back to its base, exactly
        return;
    }
    bhOn_ = true;
    bhApply();
    // Hawking radiation: rare sparks, each chunk a pure function of (seed, chunk index). 1.59 Sparks a:
    // from h = 0.35 + 0.5 (1 - a) on, up to 2.5 a^1.32 per second at the horizon (a = 1: from 35 %, 2.5 / s,
    // the 1.53..1.58 density bit for bit; 0.5: from 60 %, 1 / s), level x (0.8 + 0.2 a); a = 0: none.
    const float sa = bhSparks_;
    const float sTh = sa >= 1.0f ? 0.35f : 0.35f + 0.5f * (1.0f - sa);
    if (advance && sa > 0.0f && h > sTh)
    {
        const float x = sa >= 1.0f ? (h - 0.35f) / 0.65f : (h - sTh) / (1.0f - sTh);
        const float rate = sa >= 1.0f ? 2.5f : 2.5f * std::pow(sa, 1.3219281f);
        const float p = rate * x * x * dt;
        const int64_t k = (int64_t)(clock_ / (uint64_t)kChunk);
        const uint32_t seed = Stars::seed(evo_.varSeed) ^ 0x4841574Bu;   // "HAWK"
        if (eucSparks_ != 0)
        {
            // 1.61 Euc Sparks: a spark may fly only on a hit of the Euclidean pattern, the nearer the
            // horizon the likelier (30 % at the threshold .. 100 % at the horizon), Human on its level.
            if (rhyFire_ && Rhythm::euclid(rhyK_, eucSparks_, rhy_.steps, eucRot_))
            {
                const int64_t kk = rhyK_ + (int64_t(1) << 41);
                if (0.5f * (EvoLanes::hashRnd(seed, 0, kk) + 1.0f) < 0.3f + 0.7f * x)
                    bhSpark(kk * 4 + 3, 0.5f + 0.5f * (0.5f * (EvoLanes::hashRnd(seed, 1, kk) + 1.0f)), (0.8f + 0.2f * sa) * rhyFireLvl_);
            }
        }
        else if (0.5f * (EvoLanes::hashRnd(seed, 0, k) + 1.0f) < p)
            bhSpark(k * 4 + 3, 0.5f + 0.5f * (0.5f * (EvoLanes::hashRnd(seed, 1, k) + 1.0f)), 0.8f + 0.2f * sa);
    }
    layers_.blackHole().tick(h, bhEnv_, progLay_ != 0.0f ? bhCents_ + progLay_ : bhCents_);   // 1.56
}

// The effect at horizon h on the values readParams() read (bhBase_): multiplications by 1 and
// additions of 0 at h = 0, so the last call on the way out leaves every value exactly as read.
//   Time dilation: filter LFO, evolution clock, mod LFOs, Gravity, Vox LFO, Drift, Wow / flutter and the
//     free star clock run at 1 - 0.96 h^2 of their speed (4 % at the horizon); the echo time grows x (1 + h^2).
//   Redshift: darker voice filter (-2 oct x h^2), Air -6 dB x h^2, more reverb damping; the pitch
//     (bhCents_, every voice, chord tone, sub, star, water note, string, resonator) and the bus low-pass
//     are in bhTick() / NebulaBlackHole.h.
//   Spaghettification: unison Detune x (1 + 3 h^2), Spread + 0.6 h^2; a running Grain cloud sprays and spreads.
//   Event horizon: from 90 % (until it falls under 85 %) the reverb is held by the Spectral Freeze and the
//     mix leans wet (+ up to 30 % of the way, smoothstep 0.86 .. 0.96; the bus gets x (1 + 0.8 e) for the quieter freeze).
inline void Nebula::bhApply()
{
    const BhBase& b = bhBase_;
    const float h = bhH_, h2 = h * h;
    const float tf = 1.0f - 0.96f * h2;
    bhTf_ = tf;
    lfoInc_ = b.lfoInc * tf;
    evoStep_ = b.evoStep * (double)tf;
    for (int i = 0; i < Move::kLfos; ++i) modInc_[i] = b.modInc[i] * (double)tf;
    gravInc_ = b.grav * (double)tf;
    vlfoInc_ = b.vlfo * (double)tf;
    starSec_ = b.starSec / (double)tf;
    driftCoef_ = driftCoef0_ * tf;
    fxc_.dlyTarget = std::min(b.dly * (1.0f + h2), 1.98f * sr_);
    if (h == 0.0f) fxc_.dlyTarget = b.dly;
    cutLogBase_ = clamp(b.cutLog - 2.0f * h2, 5.3f, 14.2f);
    if (h == 0.0f) cutLogBase_ = b.cutLog;
    fxc_.airDb = b.air - 6.0f * h2;
    fxc_.revDamp = clamp(b.revDamp + 0.4f * h2, 0.0f, 1.0f);
    if (h == 0.0f) fxc_.revDamp = b.revDamp;
    det_ = std::min(b.det * (1.0f + 3.0f * h2), std::max(b.det, 90.0f));
    spr_ = clamp(b.spr + 0.6f * h2, 0.0f, 1.0f);
    if (h == 0.0f) spr_ = b.spr;
    layers_.grain().spreadT = h > 0.0f ? clamp(b.grainSpread + 0.5f * h, 0.0f, 1.0f) : b.grainSpread;   // latched only while it runs
    layers_.grain().sprayT = h > 0.0f ? clamp(b.grainSpray + 0.3f * h, 0.0f, 1.0f) : b.grainSpray;
    if (h >= 0.9f) bhSpec_ = true;
    else if (h < 0.85f) bhSpec_ = false;
    fxc_.specOn = b.spec || bhSpec_;
    float e = (h - 0.86f) / 0.1f;
    e = e <= 0.0f ? 0.0f : (e >= 1.0f ? 1.0f : e * e * (3.0f - 2.0f * e));
    fxc_.revMix = e > 0.0f ? clamp(b.revMix + (1.0f - b.revMix) * 0.3f * e, 0.0f, 1.0f) : b.revMix;
}

// One Hawking spark (k = its random index): a high note of the key (the scale, or the drone's pitch
// classes with Scale Free), C6 .. B7, short (0.25 .. 0.9 s) and glassy, anywhere in the stereo field.
inline void Nebula::bhSpark(int64_t k, float vel, float lv)
{
    const uint32_t seed = Stars::seed(evo_.varSeed) ^ 0x5350524Bu;   // "SPRK"
    auto u = [&](int lane) { return clamp(0.5f * (EvoLanes::hashRnd(seed, lane, k) + 1.0f), 0.0f, 0.99999f); };
    uint16_t mask = 0;
    if (scaleMask_ != 0)
    {
        for (int p = 0; p < 12; ++p)
            if (Harmony::inScale(scaleMask_, root_, p)) mask |= (uint16_t)(1u << p);
    }
    else
    {
        for (const auto& v : voices_)
            if (v.env.isActive() && v.note >= 0) mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));
        if (mask == 0) mask = (uint16_t)(1u << root_);
    }
    int cand[24], nc = 0;
    for (int n = 84; n < 108; ++n) if ((mask >> Harmony::pc(n)) & 1u) cand[nc++] = n;
    if (nc == 0) return;
    const int note = cand[std::min(nc - 1, (int)(u(2) * (float)nc))];
    const float cents = tuning_ != 0 ? centerCents_ + Harmony::justDev(note - centerPc_) : 0.0f;
    const float hz = 440.0f * std::exp2(((float)(note - 69) * 100.0f + cents) / 1200.0f);
    layers_.blackHole().spark(hz, clamp(vel, 0.0f, 1.0f), 2.0f * u(3) - 1.0f, 0.25f + 0.65f * u(4),
              progLay_ != 0.0f ? bhCents_ + progLay_ : bhCents_, lv);   // 1.56: + a Parallel progression; 1.59: level
}
