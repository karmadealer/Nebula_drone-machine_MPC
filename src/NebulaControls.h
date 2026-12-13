// Nebula - the control code: the per-block parameter read, mood macros, unison layout, the routes to the stages.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header: Nebula.cpp includes it after
// the class definition. readParams() turns the block's snapshot into the engines' controls (vc_, fxc_, the layers'
// targets), one function per owner in a fixed order; the Black Hole's control code is in NebulaControlBh.h.
#pragma once

// The block's controls from its parameter snapshot (filled here; ctx may be null in reset()). Evolved targets
// are computed at the control ticks from the bases read here. Each owner's controls in turn, in this order: the
// macros and POWER act on what the voice and effect reads wrote, the routes and the Black Hole keep what all of
// them left as their bases.
inline void Nebula::readParams(const mpc::ProcessContext* ctx)
{
    fillSnapshot(snap_);
    const ParamSnapshot& ps = snap_;
    BlockRead r;
    r.ctx = ctx;
    readQuality(ps);        // Voices, Unison, Quality, the CPU Guard's caps
    readColourGrain(ps);    // the Colour and Grain inserts
    readVoice(ps);          // oscillators, amp, bus levels, Strum, subharmonics, Cross FM, filter, shimmer
    readEffects(ps, r);     // delay (and the tempo: r.bpm), freeze, reverb, the 1.66 modes
    readHarmony(ps, r);     // evolution (r.segLen), harmony, tuning, the DUO key (r.chords)
    readInserts(ps);        // Strings (in the key just read), Texture
    readWater(ps, r.bpm);
    readSpace(ps);          // Cosmos, City, Endless + Satellite
    readBrass(ps);          // the 1.65 brass voice: Sub Shape, filter envelope, Vel Bright, Key Track, VLFO Delay

    applyMacros(ctx ? ctx->numFrames : 0);
    // 1.65 POWER (Express; 1.68: any route): the drive and ensemble share of the gesture (the cutoff / level / detune
    // share is in modTick()), from the value the last control tick left. 0 = nothing touched.
    if (const float pw = mod_.frame().power; pw != 0.0f)
    {
        fxc_.drive = clamp(fxc_.drive + 0.30f * pw, 0.0f, 1.0f);
        fxc_.ensMix = clamp(fxc_.ensMix + 0.35f * pw, 0.0f, 1.0f);
    }

    readMovement(ps, r);    // mod routes, binaural, chord progression, rhythm, sources
    readRoutes(ps);         // the routes to the stages' own destinations and their bases, Press Curve
    readStars(ps, r.bpm);   // the Constellation
    readTransport(ps, r);   // the transport, Orbit
    readBlackHole(ps);      // its settings and the values it acts on

    for (auto& v : vox_) setEnv(v, v.fadeRel ? vc_.holdFade : vc_.ampRel);
}

// Voices, Unison, Quality and the CPU Guard's caps.
inline void Nebula::readQuality(const ParamSnapshot& ps)
{
    voiceLimit_ = clamp(ps.global.voices, 2, kMaxVoices);
    vc_.unison = clamp(ps.global.unison, 1, kMaxUni);
    // 1.9 Quality: Eco caps the unison (the extra oscillators fade out through the unison
    // gain glide) and runs the Classic reverb (Lush crossfades out); High oversamples the tape.
    quality_ = clamp(ps.global.quality, 0, 2);
    if (quality_ == kQEco && vc_.unison > kEcoUni) vc_.unison = kEcoUni;
    // 1.49 CPU Guard: while it thins, a lower unison (faded through the unison gain glide, like Eco)
    // and fewer voices for new notes. Level 0 caps nothing (the values above, bit for bit).
    if (guard_.level() > 0)
    {
        vc_.unison = std::min(vc_.unison, kGuardUni[guard_.level()]);
        voiceLimit_ = std::min(voiceLimit_, kGuardVox[guard_.level()]);
    }
    fxc_.hiT = quality_ == kQHigh ? 1.0f : 0.0f;
    fxc_.eco = quality_ == kQEco;
}

// The Colour and Grain inserts.
inline void Nebula::readColourGrain(const ParamSnapshot& ps)
{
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
    layers_.grain().seedT = mod_.frame().evo.varSeed;
    // 1.40 Loop Grain: while Loop is On the loop feeds the cloud and opens it by this much.
    if (ps.loop.on && ps.loop.grain > 0.0f)
        layers_.grain().mixT = clamp(layers_.grain().mixT + ps.loop.grain * 0.01f, 0.0f, 1.0f);
}

// The voice controls (oscillators, amp, unison spread, Strum, subharmonics, Cross FM, filter) and the bus levels
// read with them (Low Cut, Air, Drive, Ensemble, Delay / Reverb mix, Master, shimmer).
inline void Nebula::readVoice(const ParamSnapshot& ps)
{
    wave1_ = (float)ps.osc.wave1; morph1_ = ps.osc.morph1 * 0.01f;
    wave2_ = (float)ps.osc.wave2; morph2_ = ps.osc.morph2 * 0.01f;
    cents1Base_ = ps.osc.oct1 * 1200.0f + ps.osc.semi1 * 100.0f + ps.osc.fine1;
    cents2Base_ = ps.osc.oct2 * 1200.0f + ps.osc.semi2 * 100.0f + ps.osc.fine2;
    vc_.subT = ps.osc.sub * 0.01f * 0.8f;
    noiseBase_ = ps.osc.noise * 0.01f * 0.5f;
    vc_.noiseTone = clamp(ps.osc.noiseTone, 200.0f, 8000.0f);
    cutLogBase_ = std::log2(clamp(ps.filter.cutoff, 40.0f, 18000.0f));
    vc_.reso = clamp(ps.filter.reso * 0.01f, 0.0f, 0.9f);
    vc_.lfoDepth = ps.filter.lfoDepth * 0.01f * 1.5f;   // octaves
    lfoInc_ = clamp(ps.filter.lfoRate, 0.01f, 2.0f) * (float)kChunk / sr_;
    vc_.drift = ps.osc.drift * 0.01f;
    vc_.wow = ps.osc.wow * 0.01f;
    vc_.ampAtk = ps.amp.attack; vc_.ampRel = ps.amp.release; vc_.holdFade = ps.amp.holdFade;
    vc_.ampDec = ps.amp.decay; vc_.ampSus = clamp(ps.amp.sustain / 100.0f, 0.0f, 1.0f);   // 1.35 (100 % = exactly 1)
    vc_.atkCurve = clamp(ps.amp.atkCurve * 0.01f, -1.0f, 1.0f); vc_.relCurve = clamp(ps.amp.relCurve * 0.01f, -1.0f, 1.0f);
    fxc_.lowCut = clamp(ps.fx.lowCut, 20.0f, 200.0f);
    fxc_.airDb = ps.fx.air * 0.01f * 8.0f;
    fxc_.drive = ps.fx.drive * 0.01f;
    fxc_.ensMix = ps.fx.ensMix * 0.01f; ensDepthBase_ = ps.fx.ensDepth * 0.01f;
    fxc_.dlyMix = ps.fx.dlyMix * 0.01f;
    fxc_.revMix = clamp(ps.fx.revMix * 0.01f, 0.0f, 1.0f);
    fxc_.master = dbToGain(ps.global.master);
    vc_.det = ps.osc.detune; vc_.spr = ps.osc.spread * 0.01f;
    pan1_ = ps.osc.pan1 * 0.01f; pan2_ = ps.osc.pan2 * 0.01f;
    lvl1_ = ps.osc.level1 * 0.01f; lvl2_ = ps.osc.level2 * 0.01f;
    // 1.27 Strum settings (the step clock runs in VoiceStrum::tick()).
    vc_.strumAmtT = clamp(ps.strum.amt * 0.01f, 0.0f, 1.0f);
    vc_.strumMode = clamp(ps.strum.mode, 0, 3);
    vc_.strumBeats = std::max(0.01f, divisionBeats(ps.strum.div));
    {   // 1.33 Strum Poly: N steps in the time of M divisions (1:1 leaves the value as it was)
        const int sp = clamp(ps.strum.poly, 0, PolyRatios::kCount - 1);
        if (sp != 0) vc_.strumBeats = std::max(0.01, vc_.strumBeats * (double)PolyRatios::kM[sp] / (double)PolyRatios::kN[sp]);
    }
    // 1.33 subharmonics (chunk glide in VoiceSynth::tick(), increments in VoiceSynth::voiceControl()).
    vc_.subh1Div = clamp(ps.subh.div1, 0, 14) + 2;
    vc_.subh2Div = clamp(ps.subh.div2, 0, 14) + 2;
    vc_.subh1T = clamp(ps.subh.lvl1 * 0.01f, 0.0f, 1.0f) * 0.5f;
    vc_.subh2T = clamp(ps.subh.lvl2 * 0.01f, 0.0f, 1.0f) * 0.5f;
    // 1.34 Cross FM (VoiceSynth::xfmTick() glides the depth and maps the voices).
    vc_.xfmT = clamp(ps.xfm.amt * 0.01f, 0.0f, 1.0f);
    vc_.xfmMode = clamp(ps.xfm.mode, 0, 2);
    vc_.xfmTone = clamp(ps.xfm.tone * 0.01f, 0.0f, 1.0f);
    vc_.strumRing = clamp(ps.strum.ring * 0.01f, 0.1f, 8.0f);
    // 1.31 multimode filter (VoiceFilter::tick() crossfades config changes, glides Flt FM).
    vc_.fltT.m1 = clamp(ps.filter.mode1, 0, 5);   // 1.65: + 5 LP24 Warm
    vc_.fltT.m2 = clamp(ps.filter.mode2, 0, 4);
    vc_.fltT.route = vc_.fltT.m2 != 0 ? clamp(ps.filter.route, 0, 1) : 0;   // no filter 2: route moot
    vc_.flt2Oct = clamp(ps.filter.f2Oct, -4.0f, 4.0f);
    vc_.flt2Reso = clamp(ps.filter.f2Reso * 0.009f, 0.0f, 0.9f);
    vc_.fltFmT = clamp(ps.filter.fm * 0.01f, 0.0f, 1.0f);
    // 1.32 shimmer (applied in EffectsEngine::fxTick()).
    fxc_.shimBlend = clamp(ps.fx.shimBlend * 0.01f, 0.0f, 1.0f);
    fxc_.shimMode = clamp(ps.fx.shimMode, 0, 3);
}

// The delay (the block's tempo: r.bpm), freeze and reverb, the 1.66 effect modes.
inline void Nebula::readEffects(const ParamSnapshot& ps, BlockRead& r)
{
    const mpc::ProcessContext* ctx = r.ctx;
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
    fxc_.dlyRatio = ppRatio(ps.fx.ppRatio);   // 1.80
    fxc_.ensVintage = ps.fx.ensMode == 1;
    r.bpm = bpm;
}

// The evolution's settings (its segment length: r.segLen), harmony and tuning, the key with DUO (r.chords).
inline void Nebula::readHarmony(const ParamSnapshot& ps, BlockRead& r)
{
    // Evolution (ModulationEngine): Evo Speed, Randomness, Variation, Evo Freeze; how far the lanes move the sound.
    r.segLen = mod_.readEvolution(ps.evo);   // s
    depth_ = clamp(ps.evo.depth * 0.01f, 0.0f, 1.0f);
    stab_ = clamp(ps.evo.stability * 0.01f, 0.0f, 1.0f);
    movement_ = clamp(ps.evo.movement * 0.01f, 0.0f, 1.0f);

    // Harmony & tuning.
    chordIdx_ = clamp(ps.harm.droneVox, 0, Harmony::kNumChords - 1);
    voicing_ = clamp(ps.harm.voicing, 0, 2);
    chordOct_ = clamp(ps.harm.chordOct, -1, 1);
    vc_.chordLvlT = clamp(ps.harm.chordLvl * 0.01f, 0.0f, 1.0f);
    music_.root = clamp(ps.harm.root, 0, 11);
    music_.scaleMask = Harmony::scaleMask(ps.harm.scale);
    harmDrift_ = clamp(ps.harm.harmDrift * 0.01f, 0.0f, 1.0f);
    music_.tuning = clamp(ps.harm.tuning, 0, 2);
    int planet = ps.harm.planet;
    // 1.74 DUO: one key for both engines. SOLO: Scale Free counts as natural minor (Drone Voices and layers stay in the
    // key of the chords). BED: the SOLO's key; its layers stay on the notes of the chord.
    const bool chords = duoKey_ && ps.harm.bedFrom != 0;   // 1.77: As Played leaves both engines to themselves
    if (chords && !under_ && music_.scaleMask == 0) music_.scaleMask = duoScale(0);
    if (isBed_) { music_.root = bkRoot_; music_.scaleMask = bedMask_ != 0 ? bedMask_ : bkMask_; music_.tuning = bkTuning_; planet = bkPlanet_; }
    if (music_.tuning == 2) Harmony::planet(planet, music_.centerPc, music_.centerCents);
    else { music_.centerPc = music_.root; music_.centerCents = 0.0f; }
    r.chords = chords;
}

// The Strings insert (tuned to the key) and the Texture source.
inline void Nebula::readInserts(const ParamSnapshot& ps)
{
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
    layers_.strings().rootT = music_.root; layers_.strings().maskT = isBed_ ? bkMask_ : music_.scaleMask; layers_.strings().tuningT = music_.tuning;
    layers_.strings().centerPcT = music_.centerPc; layers_.strings().centerCentsT = music_.centerCents;
    // 1.20 Texture (stage skipped while Tex Mix is 0; values latched on the 32 grid).
    vox_.synth().tex().mixT = clamp(ps.tex.mix * 0.01f, 0.0f, 1.0f) * live_.mute(4);   // 1.60 Mute Texture (x 1: the same bits)
    vox_.synth().tex().slotT = clamp(ps.tex.slot, 0, TextureBank::kSlots - 1);
    vox_.synth().tex().pitchT = clamp(ps.tex.pitch, 0, 3);
    vox_.synth().tex().scanT = clamp(ps.tex.scan * 0.01f, 0.0f, 1.0f);
    vox_.synth().tex().posT = clamp(ps.tex.pos * 0.01f, 0.0f, 1.0f);
    vox_.synth().tex().grainT = clamp(ps.tex.grain, 20.0f, 2000.0f);
    vox_.synth().tex().toneT = clamp((ps.tex.tone - 50.0f) * 0.02f, -1.0f, 1.0f);
    vox_.synth().tex().widthT = clamp(ps.tex.width * 0.01f, 0.0f, 1.0f);
    vox_.synth().tex().quality = quality_;
    vox_.synth().tex().missingSlot = texMissing_.load(std::memory_order_relaxed);
}

// The Water layer and its sync grid.
inline void Nebula::readWater(const ParamSnapshot& ps, double bpm)
{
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
        water_.sync = clamp(ps.water.sync, 0, 4);
        water_.divBeats = water_.sync ? kWsBeats[water_.sync] : 1.0;
        water_.bpm = bpm;
    }
    layers_.water().abyssT = clamp(ps.water.abyss * 0.01f, 0.0f, 1.0f);
    layers_.water().sonarT = clamp(ps.water.sonar * 0.01f, 0.0f, 1.0f);
    layers_.water().submergeT = clamp(ps.water.submerge * 0.01f, 0.0f, 1.0f);
    layers_.water().widthT = clamp(ps.water.width * 0.01f, 0.0f, 1.0f);
}

// The Cosmos, City and Endless / Satellite layers.
inline void Nebula::readSpace(const ParamSnapshot& ps)
{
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
}

inline void Nebula::readBrass(const ParamSnapshot& ps)
{
    // 1.65 brass voice. Sub Shape (render()); the filter envelope, Vel Bright and Key Track (controlTick(): every
    // voice's own cutoff only while one of them is set, else the shared 1.64 coefficients); VLFO Delay
    // (VoiceSynth::voiceControl()). Envelope steps per control tick: attack linear (Flt Env Atk), fall exponential to
    // Sus (time constant Fall / 3: there by Fall), the Bite overshoot falls with a 40 ms time constant.
    {
        vc_.subShape = clamp(ps.osc.subShape, 0, 1);
        vc_.fenvAmt = clamp(ps.fenv.amt, -5.0f, 5.0f);
        vc_.fenvSus = clamp(ps.fenv.sus * 0.01f, 0.0f, 1.0f);
        vc_.fenvBite = clamp(ps.fenv.bite * 0.01f, 0.0f, 1.0f);
        vc_.velBright = clamp(ps.fenv.velBright * 0.01f, 0.0f, 1.0f);
        vc_.keyTrack = clamp(ps.fenv.keyTrack * 0.01f, 0.0f, 1.0f);
        vc_.fenvOn = vc_.fenvAmt != 0.0f || vc_.velBright != 0.0f || vc_.keyTrack != 0.0f;
        const float tick = (float)kChunk / sr_;   // seconds per control tick
        vc_.fenvAtkStep = std::min(1.0f, tick / (clamp(ps.fenv.atk, 1.0f, 20000.0f) * 0.001f));
        vc_.fenvFallCoef = std::exp(-3.0f * tick / (clamp(ps.fenv.fall, 10.0f, 20000.0f) * 0.001f));
        vc_.fenvBiteCoef = std::exp(-tick / 0.040f);
        vc_.vlfoDelayTicks = clamp(ps.fenv.vlfoDelay, 0.0f, 2.0f) / tick;
    }
}

// The movement's routes, the binaural space, the chord progression, the rhythm grid, the sources.
inline void Nebula::readMovement(const ParamSnapshot& ps, const BlockRead& r)
{
    const double bpm = r.bpm;
    const bool chords = r.chords;
    // Movement (ModulationEngine): LFO rates / shapes, the matrix slots, the example on trial, the XY pad.
    mod_.readRoutes(ps.mod, bpm);
    // 1.41 binaural space.
    {
        const bool on = ps.bin.on;
        if (on && !binOn_) bin_.enable();
        binOn_ = on;
        binDepth_ = clamp(ps.bin.depth * 0.01f, 0.0f, 1.0f);
    }
    // 1.39 chord progression settings (the clock runs in ChordProgression::tick()).
    {
        const int pat = chords || isBed_ ? 0 : clamp(ps.prog.pat, 0, 8);   // 1.74: with DUO the chords are played
        if (pat != vc_.progPat) vox_.prog().patternChange(pat != 0 && vc_.progPat == 0 && !starSong_);
        vc_.progPat = pat;
        vc_.progDia = ps.prog.mode == 1;   // 1.42
        static const int kBars[4] = {1, 2, 4, 8};
        vc_.progBars = kBars[clamp(ps.prog.bars, 0, 3)];
        const double bpb = beatsPerBar_ > 0.0 ? beatsPerBar_ : 4.0;
        vc_.progStepPerChunk = (double)kChunk * bpm / (60.0 * (double)sr_ * bpb * (double)vc_.progBars);
        const float g = clamp(ps.prog.glide, 10.0f, 8000.0f) * 0.001f;
        vc_.progCoef = 1.0f - std::exp(-(float)kChunk / (sr_ * g / 3.0f));   // ~95 % of the way in Prog Glide
    }
    // 1.61 rhythm settings (NebulaRhythm.h): the grid (Step Div, Steps, Swing, Step Chance, Human, the 16
    // levels), the Euclid layers and the Steps source (rhythmTick()), the Strum upgrades (VoiceStrum::tick()).
    // The Step Gate / Duck amounts are in the bus group of the snapshot (read again after the block's events).
    {
        rhythm_.beats = std::max(0.01f, divisionBeats(ps.rhythm.stepDiv));
        rhythm_.grid.steps = clamp(ps.rhythm.steps, 1, Rhythm::kMaxSteps);
        rhythm_.grid.swingO = 2.0 * (double)clamp(ps.rhythm.swing * 0.01f, 0.5f, 0.75f) - 1.0;
        rhythm_.grid.chance = clamp(ps.rhythm.chance * 0.01f, 0.0f, 1.0f);
        rhythm_.grid.human = clamp(ps.rhythm.human * 0.01f, 0.0f, 1.0f);
        rhythm_.grid.seed = Stars::seed(mod_.frame().evo.varSeed) ^ 0x52485954u;   // "RHYT"
        for (int k = 0; k < Rhythm::kMaxSteps; ++k) rhythm_.grid.lvl[k] = clamp(ps.rhythm.lvl[k] * 0.01f, 0.0f, 1.0f);
        rhythm_.eucStars = clamp(ps.rhythm.eucStars, 0, 16);
        rhythm_.eucDrops = clamp(ps.rhythm.eucDrops, 0, 16);
        rhythm_.eucSparks = clamp(ps.rhythm.eucSparks, 0, 16);
        rhythm_.eucRot = clamp(ps.rhythm.eucRotate, 0, 15);
        const bool sq = mod_.usesSource(Move::kSrcSteps);
        if (!sq) { rhythm_.seqVal = rhythm_.seqT = 0.0f; rhythm_.seqK = INT64_MIN; }
        rhythm_.seqOn = sq;
        rhythm_.seqGlide = clamp(ps.rhythm.seqGlide * 0.01f, 0.0f, 1.0f);
        rhythm_.eucPulsar = ps.cosmos.on && ps.cosmos.pulsar > 0.0f ? clamp(ps.rhythm.eucPulsar, 0, 16) : 0;   // 1.62
        rhythm_.tickOn = rhythm_.eucStars != 0 || rhythm_.eucDrops != 0 || rhythm_.eucSparks != 0 || rhythm_.eucPulsar != 0 || sq;
        if (!rhythm_.tickOn) rhythm_.fire = false;
        vc_.arpPat = clamp(ps.rhythm.arpPat, 0, 5);
        vc_.ratchet = clamp(ps.rhythm.ratchet * 0.01f, 0.0f, 1.0f);
        vc_.arpChance = clamp(ps.rhythm.arpChance * 0.01f, 0.0f, 1.0f);
        vc_.accent = clamp(ps.rhythm.accent * 0.01f, 0.0f, 1.0f);
        vc_.arpExt = vc_.arpPat != 0 || vc_.ratchet > 0.0f || vc_.arpChance < 1.0f || vc_.accent > 0.0f || rhythm_.grid.human > 0.0f;
    }
    // The sources a route uses and their rates, the Tide, Gravity, the Flyby settings, Express and the macros
    // (ModulationEngine).
    mod_.readSources(ps.mod, bpm, beatsPerBar_);
}

// The routes that open the Grain / Strings stages and those to the stages' own destinations (1.36, 1.55, 1.68,
// 1.69) with their bases; the Press Curve.
inline void Nebula::readRoutes(const ParamSnapshot& ps)
{
    // 1.19: a route to Grain Mix / Str Mix runs that stage even at Mix 0 (the route opens it).
    {
        bool gm = false, sm = false;
        mod_.forEachRoute([&](int d) { gm = gm || d == Move::kGrainMix; sm = sm || d == Move::kStrMix; });
        layers_.grain().modOn = gm; layers_.strings().modOn = sm;
    }
    // 1.36: routes to the Colour / Texture / Water / Pulse / Strum destinations. The knob values are
    // kept as bases; applyExtMod() adds the slewed route values (here and after every modTick(), so
    // the stages, which latch their targets on the 32 / 128 grid, see the same values whatever the
    // block size). No route = nothing touched (bit-exact 1.35). A route to a mix opens its stage at 0.
    {
        bool ext = false, pl = false, col = false, e155 = false, e168 = false, e169 = false, e180 = false, rev = false, pul = false;
        auto see = [&](int d)
        {
            if (d == Move::kPower || d == Move::kVolume) return;   // 1.68: POWER is played in modTick() / above, never here
            ext = true; pl = pl || d == Move::kPulse; col = col || d <= Move::kResoMix;
            e155 = e155 || (d >= Move::kFirst155Dest && d < Move::kPower);          // 1.55
            e168 = e168 || (d >= Move::kFirst168Dest && d < Move::kFirst169Dest);   // 1.68
            e169 = e169 || (d >= Move::kFirst169Dest && d < Move::kVolume);                                 // 1.69
            e180 = e180 || d >= Move::kFirst180Dest;                                                       // 1.80
            rev = rev || d == Move::kRevModeD;
            pul = pul || d == Move::kPulsarD;
        };
        mod_.forEachRoute([&](int d) { if (d >= Move::kFirstExtDest) see(d); });
        extMod_ = ext; pulseExt_ = pl; layers_.colour().modOn = col;
        ext155_ = e155;
        ext168_ = e168;
        ext169_ = e169;
        if (!e180) scnStep_ = dlyStep_ = ensStep_ = revStep_ = 0;   // 1.80: no route, no step left over
        ext180_ = e180; revRouted_ = rev;
        // 1.69: a Pulsar route plays the Euc Pulsar pattern even while the Pulsar knob is at 0 (as the knob would).
        if (pul && rhythm_.eucPulsar == 0 && ps.cosmos.on)
        {
            rhythm_.eucPulsar = clamp(ps.rhythm.eucPulsar, 0, 16);
            rhythm_.tickOn = rhythm_.tickOn || rhythm_.eucPulsar != 0;
        }
        if (ext)
        {
            extBase_[3] = vox_.synth().tex().mixT; extBase_[4] = vox_.synth().tex().scanT; extBase_[5] = layers_.water().levelT; extBase_[6] = vc_.strumAmtT;
            if (e155)   // 1.55: the values just read, as the bases of apply155()
            {
                Base155& b = b155_;
                b.xfm = vc_.xfmT; b.xfmTone = vc_.xfmTone; b.sub1 = vc_.subh1T; b.sub2 = vc_.subh2T;
                b.div1 = vc_.subh1Div; b.div2 = vc_.subh2Div;
                b.sus = vc_.ampSus; b.ac = vc_.atkCurve; b.rc = vc_.relCurve;
                b.m1 = vc_.fltT.m1; b.m2 = vc_.fltT.m2; b.route = clamp(ps.filter.route, 0, 1);
                b.f2oct = vc_.flt2Oct; b.fm = vc_.fltFmT; b.bl = fxc_.shimBlend; b.shMode = fxc_.shimMode;
            }
            if (e168)   // 1.68: the values just read (after the moods and POWER), as the bases of apply168()
            {
                Base168& b = b168_;
                b.atk = vc_.ampAtk; b.rel = vc_.ampRel; b.fatk = clamp(ps.fenv.atk, 1.0f, 20000.0f);
                b.drive = fxc_.drive; b.city = layers_.city().levelT; b.rate = layers_.city().rate; b.dist = layers_.city().distT;
            }
            if (e169)   // 1.69: the Cosmos values just read (Cosmos Level already muted), as the bases of apply169()
            {
                Base169& b = b169_;
                b.lvl = layers_.cosmos().levelT; b.whis = layers_.cosmos().whis; b.chorus = layers_.cosmos().chorus; b.pulsar = layers_.cosmos().pulsar;
                b.hiss = layers_.cosmos().hiss; b.stat = layers_.cosmos().stat; b.tone = layers_.cosmos().toneT;
            }
            if (e180)   // 1.80: the values just read, as the bases of apply180()
            {
                Base180& b = b180_;
                b.cosKey = layers_.cosmos().keyAmt; b.cosWid = layers_.cosmos().widthT;
                b.scene = layers_.city().scene; b.cityTone = layers_.city().toneT;
                b.dly = fxc_.dlyPP ? 1 : 0; b.ens = fxc_.ensVintage ? 1 : 0; b.revMode = clamp(ps.fx.revMode, 0, 2);
            }
            applyExtMod();
        }
    }
    prsCurve_ = clamp(ps.mod.prsCurve, 0, 2);
}

inline void Nebula::readStars(const ParamSnapshot& ps, double bpm)
{
    // Constellation.
    stars_.on = ps.stars.on;
    stars_.lvlT = clamp(ps.stars.level * 0.01f, 0.0f, 1.0f) * kStarGain * live_.mute(1);   // 1.60 Mute Stars
    stars_.dens = clamp(ps.stars.dens * 0.01f, 0.0f, 1.0f);
    stars_.len = clamp(ps.stars.len, 0.2f, 12.0f);
    stars_.sync = ps.stars.sync == 1;
    stars_.beats = (double)divisionBeats(clamp(ps.stars.div, 0, 16));
    stars_.sec = stars_.sync ? stars_.beats * 60.0 / bpm : (double)clamp(ps.stars.rate, 0.25f, 30.0f);
    stars_.chord = ps.stars.mode == 1;
    stars_.range = clamp(ps.stars.range, 1, 4);
    stars_.oct = clamp(ps.stars.oct, -2, 2);
    stars_.tone = clamp(ps.stars.tone * 0.01f, 0.0f, 1.0f);
    stars_.width = clamp(ps.stars.width * 0.01f, 0.0f, 1.0f);
}

inline void Nebula::readTransport(const ParamSnapshot& ps, const BlockRead& r)
{
    const mpc::ProcessContext* ctx = r.ctx;
    const double bpm = r.bpm;
    const float segLen = r.segLen;
    // The transport; Orbit: the evolution clock from the song position while the transport plays, Orbit Sync
    // (ModulationEngine).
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
    mod_.readOrbit(ps.evo, segLen, orbit, bpm, beatsPerBar_);
}

inline void Nebula::readBlackHole(const ParamSnapshot& ps)
{
    // 1.53 Black Hole: its settings, and the values it acts on as read above (bhApply() works from
    // these, at every control tick). While it is applied the block starts from them again here.
    bh_.knob = clamp(ps.bh.horizon * 0.01f, 0.0f, 1.0f);
    bh_.red = isBed_ ? 0.0f : clamp(ps.bh.redshift, -12.0f, 0.0f);   // 1.74: the BED stays in tune
    bh_.fall = clamp(ps.bh.fallTime, 5.0f, 60.0f);
    bh_.sparks = clamp(ps.bh.sparks * 0.01f, 0.0f, 1.0f);   // 1.59
    {
        BhControl::Base& b = bh_.base;
        b.det = vc_.det; b.spr = vc_.spr; b.lfoInc = lfoInc_; b.cutLog = cutLogBase_; b.air = fxc_.airDb;
        b.revDamp = fxc_.revDamp; b.revMix = fxc_.revMix; b.dly = fxc_.dlyTarget;
        b.grainSpread = layers_.grain().spreadT; b.grainSpray = layers_.grain().sprayT;
        b.mod = mod_.rates(); b.starSec = stars_.sec;
        b.spec = fxc_.specOn;
    }
    if (bh_.on) bhApply();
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
        vc_.subT = clamp(vc_.subT * (1.0f + 0.8f * dn), 0.0f, 0.8f);
        vc_.chordLvlT = clamp(vc_.chordLvlT * (1.0f + 0.5f * dn), 0.0f, 1.0f);
        noiseBase_ *= 1.0f + 0.5f * dn;
        vc_.holdFade = clamp(vc_.holdFade * std::exp2(dn), 100.0f, 30000.0f);
        vc_.ampRel = clamp(vc_.ampRel * std::exp2(0.5f * dn), 10.0f, 30000.0f);
        fxc_.lowCut = clamp(fxc_.lowCut * std::exp2(-0.6f * dn), 20.0f, 200.0f);
    }
    if (sp != 0.0f)   // SPACE: reverb / delay amount and size, width
    {
        fxc_.revMix = clamp(fxc_.revMix + 0.3f * sp, 0.0f, 1.0f);
        fxc_.revSize = clamp(fxc_.revSize + 0.3f * sp, 0.0f, 1.0f);
        fxc_.revPre = clamp(fxc_.revPre * (1.0f + 0.6f * sp), 0.0f, 250.0f);
        fxc_.dlyMix = clamp(fxc_.dlyMix * (1.0f + sp), 0.0f, 1.0f);
        vc_.spr = clamp(vc_.spr + 0.15f * sp, 0.0f, 1.0f);
    }
    if (dr != 0.0f)   // DREAM: wide, floating, open
    {
        vc_.spr = clamp(vc_.spr + 0.35f * dr, 0.0f, 1.0f);
        vc_.det = clamp(vc_.det * (1.0f + 0.6f * dr), 0.0f, 50.0f);
        vc_.wow += 0.12f * dr;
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
        vc_.wow += 0.3f * me;
        vc_.drift += 0.25f * me;
        fxc_.revDamp = clamp(fxc_.revDamp + 0.45f * me, 0.0f, 1.0f);
        shimBase_ *= 1.0f - 0.6f * me;
        fxc_.airDb -= 4.0f * me;
        fxc_.dlyTone = clamp(fxc_.dlyTone * (1.0f - 0.5f * me), 500.0f, 12000.0f);
    }
    vc_.wow = clamp(vc_.wow, 0.0f, 1.3f);
    vc_.drift = clamp(vc_.drift, 0.0f, 1.3f);
    cutLogBase_ = clamp(cutLogBase_, 5.3f, 14.2f);
    vc_.dust = me;
}

// Unison layout: detune ratios and pan/level gains per slot (on the 128-sample grid).
inline void Nebula::layoutUnison()
{
    const float dep = depth_, harm = depth_ * (1.0f - stab_), mov = depth_ * movement_;
    const float det = vc_.det * std::exp2(mod_.frame().lane[4] * harm) * mod_.frame().detMul;
    const float spr = clamp(vc_.spr + mod_.frame().lane[6] * 0.5f * mov, 0.0f, 1.0f);
    const float bal = mod_.frame().lane[3] * 0.35f * dep;
    // Layer (mod matrix): equal-power crossfade osc1 <-> osc2 on top of the evolved balance.
    const float lay = clamp(mod_.frame().cur[Move::kLayer], -1.0f, 1.0f);
    const float l1 = lvl1_ * (1.0f + bal) * std::sqrt(1.0f - lay), l2 = lvl2_ * (1.0f - bal) * std::sqrt(1.0f + lay);
    const float norm = 1.0f / std::sqrt((float)vc_.unison);
    // 1.12.2: the 14 detune ratios only when the detune or the unison count changed.
    const bool newRatios = !uniValid_ || !sameBits(det, uniDet_) || vc_.unison != uniN_;
    uniValid_ = true; uniDet_ = det; uniN_ = vc_.unison;
    for (int k = 0; k < kMaxUni; ++k)
    {
        const float d = vc_.unison == 1 ? 0.0f : -1.0f + 2.0f * (float)k / (float)(vc_.unison - 1);
        if (newRatios)
        {
            vc_.uniR1[k] = std::exp2(d * det / 1200.0f);
            vc_.uniR2[k] = std::exp2(-d * det * 0.83f / 1200.0f);
        }
        const bool on = k < vc_.unison;
        float gl, gr;
        equalPowerPan(clamp(pan1_ + d * spr, -1.0f, 1.0f), gl, gr);
        vc_.g1LT[k] = on ? gl * l1 * norm : 0.0f; vc_.g1RT[k] = on ? gr * l1 * norm : 0.0f;
        equalPowerPan(clamp(pan2_ - d * spr, -1.0f, 1.0f), gl, gr);
        vc_.g2LT[k] = on ? gl * l2 * norm : 0.0f; vc_.g2RT[k] = on ? gr * l2 * norm : 0.0f;
    }
    fxMod_.ens = clamp(ensDepthBase_ + mod_.frame().lane[7] * 0.35f * mov, 0.0f, 1.0f);
    fxMod_.bloom = clamp(bloomBase_ * (1.0f + 0.5f * mod_.frame().lane[7] * mov), 0.0f, 1.0f);
    fxMod_.shim = clamp(shimBase_ * (1.0f + 0.5f * mod_.frame().lane[6] * mov) + mod_.frame().cur[Move::kShimmer] * 0.6f, 0.0f, 1.0f);
    fxMod_.rev = mod_.frame().cur[Move::kRevSend];
    fxMod_.fb = mod_.frame().cur[Move::kDlyFb] * 0.5f;
    fxMod_.vol = mod_.frame().cur[Move::kVolume];   // 1.76
}

// 1.36: the knob values (extBase_, read per block) + the routes' slewed values (mod_.frame().cur), clamped:
// Tex Mix, Water Level, Strum + 0.6 x mod, Tex Scan + 0.5 x mod (stages that latch on the control
// grid). Pulse: + 0.6 x mod per 32-sample chunk through pulseRing_ (the bus loop reads it). Colour
// (Vowel + 2 x mod, Fmt / Reso Mix + 0.6 x mod) runs in the bus loop too: colourSnapshot() puts its
// routes into the per-tick ring (Colour::Tick).
inline void Nebula::applyExtMod()
{
    const float* m = mod_.frame().cur;
    vox_.synth().tex().mixT = clamp(extBase_[3] + 0.6f * m[Move::kTexMix] * live_.mute(4), 0.0f, 1.0f);   // 1.60: the base is muted already
    vox_.synth().tex().scanT = clamp(extBase_[4] + 0.5f * m[Move::kTexScan], 0.0f, 1.0f);
    layers_.water().levelT = clamp(extBase_[5] + 0.6f * m[Move::kWaterLvl] * live_.mute(0), 0.0f, 1.0f);
    vc_.strumAmtT = clamp(extBase_[6] + 0.6f * m[Move::kStrum], 0.0f, 1.0f);
    pulseRing_[(clock_ / (uint64_t)kChunk) & (uint64_t)(kRing - 1)] = 0.6f * m[Move::kPulse];
    if (ext155_) apply155();
    if (ext168_) apply168();
    if (ext169_) apply169();
    if (ext180_) apply180();
}

// 1.80: routes to Cosmos Key / Width, City Scene / Tone, Dly Mode, Ens Mode and Rev Mode, on the control grid like
// apply169(). Only while a route uses one (ext180_): no route = every value exactly as readParams() read it (bit-exact
// 1.79). Cosmos Key (it also sets the City's hum and key events, as its knob does), Cosmos Width and City Tone: the knob
// + 0.6 x the slewed route, clamped 0..1 (the stages glide width and tone in 20 ms; the key share is read per chunk).
// Stepped, with a hysteresis of a quarter step (a slow route never chatters between two values): City Scene +-6 steps
// (the beds crossfade in ~1.5 s), Dly Mode / Ens Mode +-1 (Stereo / Ping-Pong, Normal / Vintage), Rev Mode +-2 (Classic,
// Lush, Vast). A new effect mode only once that effect's last mode crossfade has finished (EffectsEngine::dlySettled() etc.:
// Ping-Pong 50 ms, Vintage 50 ms, Lush 100 ms, Vast), so a switch is always one whole crossfade, never a jump. Rev Mode
// Lush / Vast follow readEffects()'s rules (Lush runs Classic in Eco); processBlock() hands the bus the mode played.
inline void Nebula::apply180()
{
    const float* m = mod_.frame().cur;
    const Base180& b = b180_;
    auto add = [](float base, float x) { return x == 0.0f ? base : clamp(base + 0.6f * x, 0.0f, 1.0f); };
    auto hyst = [](int cur, float x) { return std::fabs(x - (float)cur) > 0.75f ? (int)std::lround(x) : cur; };
    const float key = add(b.cosKey, m[Move::kCosKeyD]);
    layers_.cosmos().keyAmt = key; layers_.city().keyAmt = key;
    layers_.cosmos().widthT = add(b.cosWid, m[Move::kCosWidD]);
    layers_.city().toneT = add(b.cityTone, m[Move::kCityToneD]);
    scnStep_ = hyst(scnStep_, 6.0f * m[Move::kCityScnD]);
    layers_.city().scene = clamp(b.scene + scnStep_, 0, City::kBeds - 1);
    if (effects_.dlySettled()) dlyStep_ = hyst(dlyStep_, m[Move::kDlyModeD]);
    if (effects_.ensSettled()) ensStep_ = hyst(ensStep_, m[Move::kEnsModeD]);
    if (effects_.revSettled()) revStep_ = hyst(revStep_, 2.0f * m[Move::kRevModeD]);
    fxc_.dlyPP = clamp(b.dly + dlyStep_, 0, 1) == 1;
    fxc_.ensVintage = clamp(b.ens + ensStep_, 0, 1) == 1;
    if (revRouted_)
    {
        revEff_ = clamp(b.revMode + revStep_, 0, 2);
        fxc_.revLush = (revEff_ == 1 || revEff_ == 2) && quality_ != kQEco;
        fxc_.revVast = revEff_ == 2;
    }
}

// 1.69: routes to the Cosmos (Cosmos Level, Whistlers, Mag Chorus, Pulsar, Cosmic Hiss, Radio Static, Cosmos Tone),
// on the control grid like apply168(). Only while a route uses one (ext169_): no route = every value exactly as
// readParams() read it (bit-exact 1.68). Each is the knob + 0.6 x the slewed route, clamped 0..1. The stage glides
// its levels and the tone (20 ms) and whistlers / chirps are spawn rates, so nothing steps audibly. A route never
// switches COSMOS on: with COSMOS off the stage is not ticked at all (no cost).
inline void Nebula::apply169()
{
    const float* m = mod_.frame().cur;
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
    const float* m = mod_.frame().cur;
    const Base168& b = b168_;
    auto scale = [](float base, float x, float lo, float hi)
    {
        if (x == 0.0f) return base;
        const float q = std::round(clamp(x, -1.5f, 1.5f) * 96.0f) * (1.0f / 24.0f);   // octaves, 1/24 steps
        return clamp(base * std::exp2(q), lo, hi);
    };
    const float atk = scale(b.atk, m[Move::kAmpAtk], 1.0f, 20000.0f);
    const float rel = scale(b.rel, m[Move::kAmpRel], 10.0f, 30000.0f);
    if (!sameBits(atk, vc_.ampAtk) || !sameBits(rel, vc_.ampRel))
    {
        vc_.ampAtk = atk; vc_.ampRel = rel;
        for (auto& v : vox_) setEnv(v, v.fadeRel ? vc_.holdFade : vc_.ampRel);
    }
    const float fatk = scale(b.fatk, m[Move::kFenvAtkD], 1.0f, 20000.0f);
    vc_.fenvAtkStep = std::min(1.0f, ((float)kChunk / sr_) / (fatk * 0.001f));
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
//   crossfade per step, VoiceFilter::tick()); Shim Mode through Normal Reverse Swell Both (+-3; Reverse crossfades in
//   50 ms, Blend glides 20 ms).
inline void Nebula::apply155()
{
    const float* m = mod_.frame().cur;
    const Base155& b = b155_;
    auto hyst = [](int cur, float x) { return std::fabs(x - (float)cur) > 0.75f ? (int)std::lround(x) : cur; };
    vc_.xfmT = clamp(b.xfm + 0.6f * m[Move::kXfm], 0.0f, 1.0f);
    vc_.xfmTone = clamp(b.xfmTone + 0.5f * m[Move::kXfmTone], 0.0f, 1.0f);
    vc_.subh1T = clamp(b.sub1 + 0.3f * m[Move::kSub1Lvl], 0.0f, 0.5f);
    vc_.subh2T = clamp(b.sub2 + 0.3f * m[Move::kSub2Lvl], 0.0f, 0.5f);
    subStep_ = hyst(subStep_, 3.0f * m[Move::kSubDiv]);
    if (subStep_ == 0) { vc_.subh1Div = b.div1; vc_.subh2Div = b.div2; }
    else
    {
        static const int kLad[7] = {2, 3, 4, 6, 8, 12, 16};
        auto shift = [&](int div)
        {
            int p = 0;
            while (p < 6 && kLad[p + 1] <= div) ++p;   // the ladder step at or under the knob's divisor
            return kLad[clamp(p + subStep_, 0, 6)];
        };
        vc_.subh1Div = shift(b.div1); vc_.subh2Div = shift(b.div2);
    }
    // Envelope: quantised, and the voices' envelopes recomputed only when a value really changed.
    {
        const float ms = m[Move::kEnvSus], ma = m[Move::kAtkCrv], mr = m[Move::kRelCrv];
        const float sus = ms == 0.0f ? b.sus
            : clamp(std::round(clamp(b.sus + 0.6f * ms, std::min(b.sus, 0.02f), 1.0f) * 200.0f) * 0.005f, std::min(b.sus, 0.02f), 1.0f);
        const float ac = ma == 0.0f ? b.ac : std::round(clamp(b.ac + ma, -1.0f, 1.0f) * 100.0f) * 0.01f;
        const float rc = mr == 0.0f ? b.rc : std::round(clamp(b.rc + mr, -1.0f, 1.0f) * 100.0f) * 0.01f;
        if (!sameBits(sus, vc_.ampSus) || !sameBits(ac, vc_.atkCurve) || !sameBits(rc, vc_.relCurve))
        {
            vc_.ampSus = sus; vc_.atkCurve = ac; vc_.relCurve = rc;
            for (auto& v : vox_) setEnv(v, v.fadeRel ? vc_.holdFade : vc_.ampRel);
        }
    }
    // Filter: a new step only once the last config crossfade has finished.
    if (vox_.filter().settled())
    {
        f1Step_ = hyst(f1Step_, 4.0f * m[Move::kFlt1Mode]);
        f2Step_ = hyst(f2Step_, 4.0f * m[Move::kFlt2Md]);
    }
    // 1.65: LP24 Warm (5) steps like LP (0): a route up moves it to BP / HP / Notch / Comb, down stays Warm.
    vc_.fltT.m1 = b.m1 == 5 ? (f1Step_ <= 0 ? 5 : clamp(f1Step_, 0, 4)) : clamp(b.m1 + f1Step_, 0, 4);
    vc_.fltT.m2 = clamp(b.m2 + f2Step_, 0, 4);
    vc_.fltT.route = vc_.fltT.m2 != 0 ? b.route : 0;
    vc_.flt2Oct = clamp(b.f2oct + 3.0f * m[Move::kFlt2Ofs], -4.0f, 4.0f);
    vc_.fltFmT = clamp(b.fm + 0.6f * m[Move::kFltFmD], 0.0f, 1.0f);
    fxc_.shimBlend = clamp(b.bl + 0.6f * m[Move::kShimBl], 0.0f, 1.0f);
    shStep_ = hyst(shStep_, 3.0f * m[Move::kShimMd]);
    fxc_.shimMode = clamp(b.shMode + shStep_, 0, 3);
}
