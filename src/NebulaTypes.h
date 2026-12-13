// Nebula - types shared by the plugin and its engines. Includes no engine.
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
// EvoState: the evolution state. ModFrame: the modulation of one control tick (ModulationEngine). MusicContext:
// the key of the block.
// Besides the framework it includes only the shared block NebulaMove.h (the mod destinations).
#pragma once

#include <cmath>
#include <cstdint>
#include "dsp/math.h"
#include "NebulaMove.h"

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
// 1.80 PP Ratio: Ping-Pong's right / left echo time. A value within 0.02 of a simple ratio plays that ratio exactly
// (1 : 1, 2 : 3 ... are easy to find on the knob; the default 1.5 is the 1.66 2 : 3 bit for bit); between them the
// ratio is free. kPpNames: the L : R text of each simple ratio.
struct PpRatio
{
    static constexpr int kN = 7;
    static constexpr float kVal[kN] = {0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 4.0f / 3.0f, 1.5f, 2.0f};
    static constexpr const char* kName[kN] = {"2:1", "3:2", "4:3", "1:1", "3:4", "2:3", "1:2"};
    static int named(float r)   // the simple ratio r stands for, or -1
    {
        for (int k = 0; k < kN; ++k) if (std::fabs(r - kVal[k]) <= 0.02f) return k;
        return -1;
    }
};
inline float ppRatio(float r)
{
    const int k = PpRatio::named(r);
    return k >= 0 ? PpRatio::kVal[k] : mpc::dsp::clamp(r, 0.5f, 2.0f);
}

struct FxControls
{
    float lowCut = 40.0f, airDb = 0.0f;            // Low Cut (Hz), Air (dB)
    float drive = 0.0f;                            // Tape Drive 0..1
    float ensMix = 0.0f;                           // Ensemble mix
    float dlyMix = 0.0f, dlyTarget = 20000.0f, dlyFb = 0.4f, dlyTone = 3500.0f, dlySat = 0.0f;   // delay time in samples
    float dlyRatio = 1.5f;                         // PP Ratio (Ping-Pong's right / left time; 1.5 = 2 : 3)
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

// The clock the voices' step sequencing reads (Strum / Arp, the chord progression) at a control tick: the song
// position while the MPC plays (song), else the tempo; the absolute sample clock and the block's start.
struct VoiceClock
{
    bool song = false;                 // the transport plays: steps follow the song position
    double ppqPerSample = 0.0, blockPpq = 0.0, beatsPerBar = 4.0;
    uint64_t clock = 0, blockClock = 0;
};

// A configuration of the voice filter: filter 1 mode (0 LP, 1 BP, 2 HP, 3 Notch, 4 Comb, 5 LP24 Warm), filter 2
// mode (0 Off, 1 LP, 2 BP, 3 HP, 4 Notch), route (0 serial, 1 parallel).
struct FltCfg
{
    int m1 = 0, m2 = 0, route = 0;
    bool operator!=(const FltCfg& o) const { return m1 != o.m1 || m2 != o.m2 || route != o.route; }
};

// The synthesis controls of the voices: the values the control code made of the parameters (mood macros, the
// evolution, the Black Hole and the mod routes included). Written by Nebula (readParams(), the routes, the
// evolution and the unison layout), read by the voice synthesis. A name ending in T is a target that the
// synthesis glides to at its own rate; times are in ms, levels linear, pitches in cents, the cutoff in log2 Hz.
struct VoiceControls
{
    static constexpr int kMaxUni = 7;
    static constexpr float kVoiceGain = 0.22f;   // a voice's output gain (envelope x velocity x this)
    // Amp envelope (Attack, Decay, Sustain, Release, Hold Fade, curves -1..1).
    float ampAtk = 2500.0f, ampDec = 2000.0f, ampSus = 1.0f, ampRel = 6000.0f, holdFade = 8000.0f;
    float atkCurve = 0.0f, relCurve = 0.0f;
    // Oscillators: wave positions, pitches, sub / noise levels, the cutoff, the chord tones' level.
    float pos1T = 2, pos2T = 1, cents1T = 0, cents2T = 0, subT = 0, noiseT = 0, cutLogT = 11, chordLvlT = 0.6f;
    int unison = 3;                                         // the unison voices the layout asks for
    float uniR1[kMaxUni] = {}, uniR2[kMaxUni] = {};         // unison pitch ratios of Osc 1 / Osc 2
    float g1LT[kMaxUni] = {}, g1RT[kMaxUni] = {}, g2LT[kMaxUni] = {}, g2RT[kMaxUni] = {};   // unison gains
    float det = 12, spr = 0.7f;                             // Detune (chord-tone detune), Spread
    float drift = 0.0f, driftCoef = 0.001f, wow = 0.0f;     // Drift (and its glide per tick), Wow
    float reso = 0.15f, lfoDepth = 0.0f, noiseTone = 2500.0f;
    float dust = 0.0f;                                      // the Memory dust level
    int subShape = 0;                                       // Sub Shape (0 sine, 1 parabola)
    float subh1T = 0.0f, subh2T = 0.0f;                     // subharmonic levels
    int subh1Div = 3, subh2Div = 4;                         // and divisors
    float vlfoDelayTicks = 0.0f;                            // VLFO Delay in control ticks (0 = at once)
    // Filter envelope, velocity / key tracking. fenvOn = a voice's cutoff can differ from the shared one.
    bool fenvOn = false;
    float fenvAmt = 0.0f, fenvSus = 0.6f, fenvBite = 0.0f, velBright = 0.0f, keyTrack = 0.0f;
    float fenvAtkStep = 1.0f, fenvFallCoef = 1.0f, fenvBiteCoef = 1.0f;
    // Multimode filter: the configuration, Flt FM depth, filter 2 offset (octaves) and resonance.
    FltCfg fltT;
    float fltFmT = 0.0f, flt2Oct = 0.0f, flt2Reso = 0.0f;
    // Cross FM: depth, modulator tone 0..1, mode (0 Pairs, 1 Chain, 2 Self).
    float xfmT = 0.0f, xfmTone = 0.6f;
    int xfmMode = 0;
    // Strum / Arp: Strum Amt, Ring (steps), step length (beats), mode; Arp Pattern, Ratchet, Chance, Accent;
    // arpExt = one of them (or Human) away from its default.
    float strumAmtT = 0.0f, strumRing = 2.0f;
    double strumBeats = 1.0;
    int strumMode = 0, arpPat = 0;
    float ratchet = 0.0f, arpChance = 1.0f, accent = 0.0f;
    bool arpExt = false;
    // Chord progression: pattern (0 Off), bars per chord, the free clock's step per chunk, glide, Diatonic.
    int progPat = 0, progBars = 2;
    double progStepPerChunk = 0.0;
    float progCoef = 1.0f;
    bool progDia = false;
};

// The evolution state: everything needed to replay the trajectory exactly (the project keeps it, CAPTURE / RECALL).
struct EvoState
{
    uint32_t varSeed = nebula::EvoLanes::kBaseSeed;   // seed of the re-evolved path (== base until RE-EVOLVE)
    uint32_t gen = 0;               // number of RE-EVOLVE presses
    double t = 0.0;                 // evolution clock in segments
    float filtPh = 0.0f, wowPh = 0.0f, flPh = 0.0f;   // filter LFO, wow, flutter phases
};

// The modulation of one control tick (ModulationEngine, NebulaModulation.h): the slewed value of every mod-matrix
// destination (the routes, Express, the macros, Gravity, POWER, Flyby and DUO's BED moves, summed) and what the
// voices and the movement stage make of them. Voices, layers and effects read the modulation only from here.
struct ModFrame
{
    static constexpr int kGain = nebula::Move::kNumDest;   // the extra destination: bus level (Flyby swell, POWER, BED bloom)
    static constexpr int kN = nebula::Move::kNumDest + 1;
    static constexpr int kLanes = 8;        // evolution lanes
    float cur[kN] = {};                     // slewed destination values (index nebula::Move::k..., kGain)
    float cents = 0.0f;                     // Pitch in cents (+-1200)
    float detMul = 1.0f;                    // Detune factor (1 = none)
    float cut = 0.0f;                       // Cutoff in octaves (+-6, rate-limited to 0.05 octave per tick)
    float reso = 0.0f;                      // Reso offset
    float pan0 = 0.0f, pan1 = 0.0f;         // the movement stage: pan, width and level at the start / end of the tick
    float wid0 = 1.0f, wid1 = 1.0f, gain0 = 1.0f, gain1 = 1.0f;
    float rear = 0.0f;                      // Binaural: how far behind the head (slewed; 0 while Binaural is Off)
    float power = 0.0f;                     // the POWER gesture (-1 .. 1.5)
    float vlfoPitch = 0.0f;                 // depth of the Vox LFO -> Pitch routes (each voice takes its own phase)
    double vlfoPh = 0.0;                    // the Vox LFO phase (cycles)
    int vlfoShape = 0;                      // VLFO Shape: 0 sine, 1 triangle
    // The evolution (Evolution, NebulaEvolution.h): its live state, the eight lanes (-1..1, glided over a jump) and
    // the glides that keep the filter LFO and the wow continuous over a RECALL / an orbit locate.
    EvoState evo;
    float lane[kLanes] = {};
    float lfoOff = 0.0f, wowOff = 0.0f;
    // The Vox LFO at phase ph (cycles), bipolar.
    float vlfo(double ph) const
    {
        const float p = (float)(ph - std::floor(ph));
        return vlfoShape == 0 ? mpc::dsp::fastSin01(p) : 4.0f * std::fabs(p - 0.5f) - 1.0f;
    }
};

// The key of the block (Nebula::readParams(): Root, Scale, Tuning, Planet; with DUO the player's key), read by the
// voices, the stars, the layers that play in key and the Hawking sparks.
struct MusicContext
{
    int root = 0;                 // the tonic, pitch class 0..11
    int tuning = 0;               // 0 Equal, 1 Just, 2 Cosmic
    int centerPc = 0;             // the pitch class the just intervals are measured from
    uint16_t scaleMask = 0;       // Harmony::scaleMask(Scale); 0 = Free
    float centerCents = 0.0f;     // its offset in cents (Cosmic: the planet's tone)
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
        float dlyTime, dlyFb, dlyTone, dlyMix, dlySat, ppRatio;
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
