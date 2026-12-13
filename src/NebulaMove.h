// NebulaMove.h - Phase 5 "Movement": pure functions for the mod matrix LFOs, Gravity and Flyby.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Everything here is a pure function of a phase counter (cycles, double) so that the state to
// save / capture / recall is just a handful of numbers, and the output never depends on the
// host block size (Nebula advances the counters on its absolute 32-sample grid).
#pragma once

#include "dsp/math.h"
#include "NebulaEvolve.h"

#include <cmath>
#include <cstdint>

namespace nebula
{

struct Move
{
    static constexpr int kLfos = 4;
    static constexpr int kSlots = 8;
    // Matrix sources: 0 Off, 1-4 LFO 1-4, 5-7 Gravity 1-3.
    // 1.37: + 8 Chaos (Lorenz), 9 Walk (random walk), 10 Follow (bus envelope), 11 Vox LFO (per voice).
    // 1.57: + 12 XY X, 13 XY Y (the XY pad positions, unipolar 0..1; appended).
    // 1.61: + 14 Steps (the 16-step sequence of the RHYTHM / STEPS pages, unipolar 0..1; appended).
    // 1.64: + 15 Tide (one slow sine per Tide Time / Tide Bars, bipolar; appended).
    enum Src { kSrcChaos = 8, kSrcWalk, kSrcFollow, kSrcVlfo, kSrcXyX, kSrcXyY, kSrcSteps, kSrcTide };
    static constexpr int kSources = 16;
    static constexpr int kLegacySources = 8;   // sources up to 1.36
    // Destinations (index 0 = Off). 1.19 (Phase 26): Grain / Strings destinations appended after
    // Shimmer (existing indices never move; saved projects keep their plain index).
    enum Dest { kOff = 0, kPitch, kDetune, kCutoff, kReso, kLayer, kPan, kWidth, kRevSend, kDlyFb, kShimmer,
                kGrainMix, kGrainSize, kGrainDens, kGrainSpray, kStrMix, kStrDecay, kStrBright,
                // 1.36: Colour, Texture, Water, Pulse and Strum (appended, same rule)
                kVowel, kFmtMix, kResoMix, kTexMix, kTexScan, kWaterLvl, kPulse, kStrum,
                kHorizon,   // 1.53: appended (Black Hole Horizon, applied in bhTick() on the control grid)
                // 1.55: appended (applied in applyExtMod() on the control grid, only while a route uses one):
                // Cross FM, its tone, the subharmonics (levels + the ratio, stepped), the 1.35 envelope
                // (Sustain, both curves), the multimode filter (Flt Mode / Flt2 Mode stepped, Flt2 offset,
                // Flt FM) and the shimmer extensions (Blend, Mode stepped).
                kXfm, kXfmTone, kSub1Lvl, kSub2Lvl, kSubDiv, kEnvSus, kAtkCrv, kRelCrv,
                kFlt1Mode, kFlt2Md, kFlt2Ofs, kFltFmD, kShimBl, kShimMd,
                // 1.68: POWER keeps index 41, where the 1.65 Press / Wheel lists had it (one list for every
                // route now: a mod slot or a macro plays the gesture too), then the swell times, Tape Drive and
                // the City (applied in apply168() on the control grid, only while a route uses one).
                kPower, kAmpAtk, kAmpRel, kFenvAtkD, kDriveD, kCityLvlD, kEvtRateD, kCityDistD,
                // 1.69: the Cosmos (applied in apply169() on the control grid, only while a route uses one):
                // Cosmos Level, how often whistlers / chorus chirps come, the pulsar / hiss / static levels and
                // Cosmos Tone. A route never switches COSMOS on: with COSMOS off they do nothing.
                kCosLvlD, kWhisD, kChorusD, kPulsarD, kHissD, kStaticD, kCosToneD,
                // 1.76: the level of the whole sound, reverb and echoes included (the output, before the limiter).
                kVolume,
                // 1.80: Cosmos Key / Width, City Scene (stepped) / Tone, Dly Mode, Ens Mode and Rev Mode (stepped: one
                // step at a time, only once the effect's last mode crossfade has finished), applied in apply180().
                kCosKeyD, kCosWidD, kCityScnD, kCityToneD, kDlyModeD, kEnsModeD, kRevModeD,
                kNumDest };
    static constexpr int kFirstExtDest = kVowel;     // destinations read per block in readParams()
    static constexpr int kLegacyDest = kGrainMix;   // destinations up to 1.18 (11 choices)
    static constexpr int kDest152 = kHorizon;       // destinations up to 1.52 (26 choices; soundHash)
    static constexpr int kFirst155Dest = kXfm;      // 1.55: the destinations applyExtMod() handles behind ext155_
    static constexpr int kDest167 = kPower;         // mod-slot / macro destinations up to 1.67 (41 choices)
    static constexpr int kFirst168Dest = kAmpAtk;   // 1.68: the destinations apply168() handles behind ext168_
    static constexpr int kDest168 = kCosLvlD;       // destinations up to 1.68 (49 choices, every list)
    static constexpr int kFirst169Dest = kCosLvlD;  // 1.69: the destinations apply169() handles behind ext169_
    static constexpr int kDest175 = kVolume;        // destinations up to 1.75 (56 choices, every list)
    static constexpr int kDest179 = kCosKeyD;       // destinations up to 1.79 (57 choices, every list)
    static constexpr int kFirst180Dest = kCosKeyD;  // 1.80: the destinations apply180() handles behind ext180_
    enum Shape { kSine = 0, kTri, kSaw, kSquare, kSH, kSmooth };
    // Gravity: Earth : Mars : Jupiter orbital periods.
    static constexpr double kRatio2 = 1.88, kRatio3 = 11.86;
    static constexpr uint32_t kLfoSeed = 0x4D4F5645u;   // "MOVE"

    static float smooth01(float x)
    {
        x = mpc::dsp::clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }
    static float rnd(int lfo, int64_t k) { return EvoLanes::hashRnd(kLfoSeed, 16 + lfo, k); }

    // LFO value in [-1, 1] for counter cyc (cycles). edge = width of the soft edges of Saw,
    // Square and S&H in cycles (~20 ms at the current rate), so even the stepped shapes at full
    // depth never click.
    static float lfo(int lfoIdx, int shape, double cyc, float edge)
    {
        const double fl = std::floor(cyc);
        const int64_t k = (int64_t)fl;
        const float f = (float)(cyc - fl);
        const float e = mpc::dsp::clamp(edge, 1.0e-5f, 0.25f);
        switch (shape)
        {
            case kSine: return mpc::dsp::fastSin01(f);
            case kTri:
            {
                float p = f + 0.25f; if (p >= 1.0f) p -= 1.0f;
                return 1.0f - 4.0f * std::fabs(p - 0.5f);   // 0 at f = 0, rising
            }
            case kSaw:   // rising ramp; the wrap is a short smooth fall
                if (f > 1.0f - e) return 1.0f - 2.0f * smooth01((f - (1.0f - e)) / e);
                return -1.0f + 2.0f * f / (1.0f - e);
            case kSquare:
            {
                // +1 for the first half, -1 for the second, smooth edges centred on 0 and 0.5.
                const float h = 0.5f * e;
                if (f < h) return smooth01(0.5f + f / e) * 2.0f - 1.0f;
                if (f > 1.0f - h) return smooth01((f - (1.0f - h)) / e) * 2.0f - 1.0f;
                if (f > 0.5f - h && f < 0.5f + h) return 1.0f - 2.0f * smooth01((f - (0.5f - h)) / e);
                return f < 0.5f ? 1.0f : -1.0f;
            }
            case kSH:   // new random value each cycle, reached over the edge time
            {
                const float a = rnd(lfoIdx, k - 1), b = rnd(lfoIdx, k);
                return f < e ? a + (b - a) * smooth01(f / e) : b;
            }
            case kSmooth:   // smooth random walk: random points joined by smooth curves
            default:
            {
                const float a = rnd(lfoIdx, k), b = rnd(lfoIdx, k + 1);
                return a + (b - a) * smooth01(f);
            }
        }
    }

    // Gravity: three "planets" on slightly elliptical orbits (Kepler-like: faster near
    // perihelion). g = cycles of planet 1; the others turn 1.88x and 11.86x slower.
    static float planet(double cyc, float phase0)
    {
        const double c = cyc + (double)phase0;
        const float f = (float)(c - std::floor(c));
        const float m = f + 0.035f * mpc::dsp::fastSin01(f);   // eccentric anomaly approximation
        return mpc::dsp::fastSin01(m);
    }
    // 1.45: the same orbit a quarter turn on (its "depth" axis: < 0 = the planet is behind the listener).
    static float planetCos(double cyc, float phase0)
    {
        const double c = cyc + (double)phase0;
        const float f = (float)(c - std::floor(c));
        float m = f + 0.035f * mpc::dsp::fastSin01(f) + 0.25f;
        m -= std::floor(m);
        return mpc::dsp::fastSin01(m);
    }
    static void gravity(double g, float out[3])
    {
        out[0] = planet(g, 0.0f);
        out[1] = planet(g / kRatio2, 0.31f);
        out[2] = planet(g / kRatio3, 0.67f);
    }

    // Flyby: a "comet" passing the listener. p = progress 0..1, d = closest distance (0.12..1),
    // beta = speed relative to sound (Doppler strength), dir = +1 L>R / -1 R>L.
    // Outputs (all exactly 0 outside the pass, faded in and out by a sin^2 window):
    //   cents: Doppler pitch (up while approaching, down while leaving)
    //   pan:   -1..1 sweep, fastest at the closest point
    //   swell: level boost near the closest point
    //   rev:   extra reverb send, larger for a far pass ("swell into the reverb")
    struct Fly { float cents = 0, pan = 0, swell = 0, rev = 0, rear = 0; };   // 1.45: + rear (behind the listener)
    static Fly flyby(float p, float d, float beta, float dir, float dist01)
    {
        Fly o;
        if (p <= 0.0f || p >= 1.0f) return o;
        const float s = std::sin(mpc::dsp::kPi * p);
        const float w = s * s;
        const float x = (p - 0.5f) * 3.0f;                 // position along the path
        const float r = std::sqrt(x * x + d * d);
        const float approach = -x / r;                     // +1 coming straight at us
        o.cents = 1200.0f * std::log2(1.0f / (1.0f - beta * approach)) * w;
        o.pan = dir * (x / r) * (1.0f - 0.35f * dist01) * w;
        o.swell = (d / r) * (0.45f - 0.3f * dist01) * w;
        o.rear = x > 0.0f ? (x / r) * s : 0.0f;            // 1.45: past the closest point it flies away behind us (sin window)
        // Reverb swell lags a little behind the pass and grows with distance.
        const float q = mpc::dsp::clamp((p - 0.1f) / 0.9f, 0.0f, 1.0f);
        const float sq = std::sin(mpc::dsp::kPi * q);
        o.rev = (0.15f + 0.25f * dist01) * sq * sq;
        return o;
    }
};

} // namespace nebula
