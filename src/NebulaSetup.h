// Nebula - constructor (the parameters come from NebulaParams.h, the factory programs from ProgramBank).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. MUTATE: NebulaMutator.h; the state format: NebulaStateCodec.h.
#pragma once

inline Nebula::Nebula(Nebula* top) : mpc::Plugin(makeInfo()), looper_(true, top ? nullptr : &Nebula::bedJob, this), inner_(top != nullptr), top_(top ? top : this)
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
