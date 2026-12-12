// Nebula - types shared by the plugin and its engines. Includes no engine and no other Nebula header.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// ParamSnapshot: the host parameters that the per-block control code reads, read once at the start of every block
// (or Morph piece) by Nebula::fillSnapshot() (NebulaParams.h) and constant for the rest of it. The values are raw,
// as the parameters give them: plain units (%, ms, Hz, st, ct, s, dB), choice indices and switch states, morphed
// by Program Morph where the parameter morphs. Every clamp, scaling and derivation stays with the code that uses
// the value. Engines read these named fields, never a parameter index.
#pragma once

struct ParamSnapshot
{
    static constexpr int kLfos = 4;          // Move::kLfos
    static constexpr int kSlots = 8;         // Move::kSlots
    static constexpr int kExpress = 4;       // pressure 1, 2, wheel 1, 2
    static constexpr int kMacros = 4;
    static constexpr int kMacroRoutes = 3;   // A, B, C per macro
    static constexpr int kSteps = 16;        // Rhythm::kMaxSteps

    struct Global { int voices, unison, quality; float master; } global;   // Voices, Unison, Quality, Master (dB)
    struct Osc
    {
        int wave1, oct1, semi1, wave2, oct2, semi2;
        float morph1, fine1, level1, pan1, morph2, fine2, level2, pan2;
        float detune, spread, sub, noise, noiseTone, drift, wow;
        int subShape;                         // Sub Shape
    } osc;
    struct Amp { float attack, release, holdFade, decay, sustain, atkCurve, relCurve; } amp;
    struct Filter
    {
        float cutoff, reso, lfoRate, lfoDepth;
        int mode1, mode2, route;              // Flt Mode, Flt2 Mode, Flt Route
        float f2Oct, f2Reso, fm;              // Flt2 Ofs, Flt2 Reso, Flt FM
    } filter;
    struct FiltEnv { float amt, atk, fall, sus, bite, velBright, keyTrack, vlfoDelay; } fenv;   // brass voice
    struct Subharm { int div1, div2; float lvl1, lvl2; } subh;
    struct CrossFm { float amt, tone; int mode; } xfm;
    struct Strum { float amt, ring; int mode, div, poly; } strum;
    struct Fx
    {
        float lowCut, air, drive, ensMix, ensDepth;
        int ensMode;
        bool dlySync;
        int dlyDiv, dlyMode;
        float dlyTime, dlyFb, dlyTone, dlyMix, dlySat;
        float revSize, revPre, revDamp, bloom, shimmer, revMix, shimBlend;
        int revMode, shimInt, shimMode, freezeMode;
        bool freeze;
    } fx;
    struct Evo
    {
        float speed, depth, randomness, stability, movement, variation;
        bool freeze;                          // Evo Freeze
        int orbitLen;
        bool orbit, orbSync;
        int orbDiv;
    } evo;
    struct Harmony
    {
        int droneVox, voicing, chordOct, root, scale, tuning, planet;
        float chordLvl, harmDrift;
        int bedFrom;                          // DUO Chords By
    } harm;
    struct Mood { float drone, space, dream, memory; } mood;
    struct Colour { float fmtMix, vowel, fmtShift, resoMix, resoDecay, resoBright, vowelMove; } colour;
    struct Grain { float mix, size, dens, spray, spread, rev; int pitch; bool freeze; } grain;
    struct Loop { bool on; float grain; } loop;   // Loop, Loop Grain (the looper itself reads its own)
    struct Strings { float mix, decay, bright, spread, detune; int range; } strings;
    struct Texture { float mix, scan, pos, grain, tone, width; int slot, pitch; } tex;
    struct Water
    {
        bool on;
        int scene, dropNotes, bed, sync;
        float level, depth, dropDens, sceneAmt, bedLvl, waves, wavePer, abyss, sonar, submerge, width;
    } water;
    struct Cosmos
    {
        bool on;
        int pulsarRate;
        float level, key, width, whistlers, whisFall, magChorus, chorusRise, pulsar, pulsarTone, hiss, stat, tone;
    } cosmos;
    struct City { bool on; int scene; float level, tone, evtRate, evtMix, dist, width; } city;
    struct Sky { float endless, endTime, satellite, satPace, satGlide; int endDir, endMode, satRange; } sky;
    struct Mod
    {
        int lfoShape[kLfos];
        bool lfoSync[kLfos];
        float lfoRate[kLfos];
        int lfoDiv[kLfos];
        int slotSrc[kSlots], slotDst[kSlots];
        float slotAmt[kSlots];
        // The modulation example on trial (exSlot 1..Nebula::kExSlots, 0 = none): its depth and its LFO's rate without Morph.
        int exSlot, exLfo;
        float exAmt, exRate;
        float xyX, xyY;
        float gravity, gravRate;
        int flySrc, flyNote;
        int exDst[kExpress];                  // Express routes: pressure 1, 2, wheel 1, 2
        float exDepth[kExpress];
        float prsGlide;
        int prsCurve;
        float macro[kMacros];
        int macDst[kMacros][kMacroRoutes];
        float macAmt[kMacros][kMacroRoutes];
        int tideBars, vlfoShape;              // sources: Tide, Chaos, Walk, Follow, Vox LFO
        float tideTime, chaosRate, walkRate, followTime, followGain, vlfoRate;
    } mod;
    struct Binaural { bool on; float depth; } bin;
    struct Prog { int pat, mode, bars; float glide; } prog;   // chord progression
    struct Rhythm
    {
        int stepDiv, steps;
        float swing, chance, human, seqGlide;
        float lvl[kSteps];
        int eucStars, eucDrops, eucSparks, eucRotate, eucPulsar, arpPat;
        float ratchet, arpChance, accent;
    } rhythm;
    struct Stars
    {
        bool on;
        int sync, div, mode, range, oct;
        float level, dens, len, rate, tone, width;
    } stars;
    struct BlackHole { float horizon, redshift, fallTime, sparks; } bh;
    struct Hold { bool hold; int mode; bool releaseBtn; } hold;   // HOLD, Hold Mode, RELEASE
    struct Buttons { bool capture, recall, reEvolve, fly; } buttons;   // CAPTURE, RECALL, RE-EVOLVE, FLYBY
};
