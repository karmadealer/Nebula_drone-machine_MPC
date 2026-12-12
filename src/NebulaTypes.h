// Nebula - types shared by the plugin and its engines. Includes no engine and no other Nebula header.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// ParamSnapshot: the host parameters that the per-block control code reads, read once at the start of every block
// (or Morph piece) by Nebula::fillSnapshot() (NebulaParams.h) and constant for the rest of it. The values are raw,
// as the parameters give them: plain units (%, ms, Hz, st, ct, s, dB), choice indices and switch states, morphed
// by Program Morph where the parameter morphs. Every clamp, scaling and derivation stays with the code that uses
// the value. Engines read these named fields, never a parameter index. One group is the exception: `bus`, the
// parameters of the bus stages that act after the block's events, is read again after them (Nebula::fillBus()),
// because Pad Notes / CC Map may write a parameter in the middle of the block.
//
// NebulaGrid: the control grids of the absolute sample clock. FxMod: the evolved / modulated FX values of one FX
// tick. FxControls: the effects' controls of one block (EffectsEngine). PolyRatios: the Poly ratios of Pulse and Strum.
#pragma once

// The control grids (absolute sample clock): the control tick, the FX tick, and the rings that keep one value per
// tick for a whole block (kRing FX ticks = 4096 samples; kRing chunks = 1024 samples, at least one block).
struct NebulaGrid
{
    static constexpr int kChunk = 32;     // control-rate interval in samples
    static constexpr int kFxTick = 128;   // unison layout + FX update interval
    static constexpr int kRing = 32;      // ticks remembered within a block
};

// Poly (Pulse Poly, Strum Poly): N steps in the time of M divisions (entry 0 = 1:1).
struct PolyRatios
{
    static constexpr int kCount = 9;
    static constexpr float kN[kCount] = {1, 3, 4, 5, 5, 7, 2, 3, 4};   // N steps ...
    static constexpr float kM[kCount] = {1, 2, 3, 4, 3, 4, 3, 4, 5};   // ... in the time of M divisions
};

// Evolved FX values, kept per 128-sample tick so the FX loop sees them at the right sample.
// rev / fb / vol: mod matrix offsets of the reverb send, the delay feedback and the volume (0 = none).
struct FxMod { float ens = 0.5f, bloom = 0.5f, shim = 0.15f, rev = 0.0f, fb = 0.0f, vol = 0.0f; };

// The effects' controls of one block: the values the control code made of the parameters (mood macros, Black Hole,
// mod routes included). Written by Nebula at the start of the block and at its control ticks (the Black Hole and
// the routes act there), read by the EffectsEngine after the voices and layers.
struct FxControls
{
    float lowCut = 40.0f, airDb = 0.0f;            // Low Cut (Hz), Air (dB)
    float drive = 0.0f;                            // Tape Drive 0..1
    float ensMix = 0.0f;                           // Ensemble mix
    float dlyMix = 0.0f, dlyTarget = 20000.0f, dlyFb = 0.4f, dlyTone = 3500.0f, dlySat = 0.0f;   // delay time in samples
    float revMix = 0.4f, revSize = 0.7f, revPre = 40.0f, revDamp = 0.4f;
    float shimBlend = 0.0f;
    float freezeT = 0.0f;                          // the reverb loop freeze (Freeze Mode Classic): target 0 / 1
    float master = 1.0f;                           // master gain (linear)
    float hiT = 0.0f;                              // Quality High: the 2x tape's share (target 0 / 1)
    int shimInt = 0, shimMode = 0;                 // Shim Intvl, Shim Mode
    bool revLush = false, revVast = false;         // Rev Mode Lush loop (Vast runs on it, except in Eco), Vast
    bool dlyPP = false, ensVintage = false;        // Dly Mode Ping-Pong, Ens Mode Vintage
    bool specOn = false;                           // Spectral Freeze (Freeze with Freeze Mode Spectral, or the Black Hole)
    bool eco = false;                              // Quality Eco
    // The mix rule while the mood macros settle after a reset / program change (their ~60 ms glide from the
    // previous program): a mix move <= 0.05 applies at once (else every change ramps over 128 samples).
    bool mixLegacy = true;
};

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
    struct Buttons { bool capture, recall, reEvolve, fly, collapse; } buttons;   // CAPTURE, RECALL, RE-EVOLVE, FLYBY, COLLAPSE
    // The bus stages that act after the block's events: read at the start of the block and again after its
    // events (Nebula::fillBus()).
    struct Bus
    {
        float monoBass, monoFreq;             // Mono Bass (on at >= 0.5), Mono Freq
        float pulse, pulseWidth;              // Pulse, Pulse Width
        int pulseDiv, pulseShape, pulsePoly;
        float stepGate, duck;                 // Step Gate, Duck
        int stepShape, duckDiv, duckShape;
        int revMode;                          // Rev Mode (EffectsEngine::fxTick(): the shimmer interval of Classic)
        float loopLvl, loopSpeed;             // the looper: Loop Level, Loop Speed, Loop Bars, Loop, LOOP REC, Loop Rev
        int loopBars;
        bool loopOn, loopRec, loopRev;
    } bus;
};
