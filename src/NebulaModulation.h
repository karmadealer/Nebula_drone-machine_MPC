// Nebula - ModulationEngine: the evolution (the eight lanes, Orbit, CAPTURE / RECALL / RE-EVOLVE: support class
// Evolution, NebulaEvolution.h) and the movement: the mod matrix (4 LFOs, Gravity's three planets, the sources Chaos,
// Walk, Follow, Vox LFO, XY pad, Steps and Tide), Express (pad pressure, mod wheel), the 4 macros, POWER, Flyby and the
// binaural front / back amount, on the 32-sample control grid, into a ModFrame (NebulaTypes.h).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Per block Nebula hands the engine the block's parameters: readEvolution() / readOrbit() (the snapshot's evo group),
// readRoutes() (LFOs, slots, the example on trial, XY) and readSources() (sources, Tide, Gravity, Flyby settings,
// Express, macros), from the snapshot's mod group and the tempo. Per control tick evolve() steps the evolution (last
// in the tick: it clears the CAPTURE / RECALL / RE-EVOLVE requests) and tick() advances the phases, runs the sources a route uses (nothing for the others),
// sums every route into its destination, slews the sums (~10 ms, ~30 ms for the cutoff; a state load or a RECALL
// glides over the jump in ~1.5 s) and writes the frame. Voices, layers and effects read the modulation only from
// frame(); the Follow source measures the synth bus through follow().
//
// The engine owns the evolution state, the LFO / Gravity phases and the sources' state, live and captured (CAPTURE /
// RECALL), and the mod / source blocks of the extra state (packMod / readMod, packSrc / readSrc: the same bytes as
// ever). What belongs to the rest of Nebula a tick gets in its Tick (the song position, the mod wheel, the Steps
// source, Binaural On; for evolve() the filter LFO rate, Wow, the Black Hole's time factor, the sound's hash) or asks
// for through a port (Nebula::ModPort):
//   float pressure()              the pad pressure target (Press Curve applied)
//   float flySpeed(), flyDist()   the Flyby settings, read live when a pass starts
//   int flyDir()
//   void bedMod(float* raw)       DUO's BED: Drama, a new chord's bloom, Make Room, added to the sums
// The Black Hole slows the engine's clocks through rates() / dilate().
// Includes no engine.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "dsp/math.h"
#include "NebulaMove.h"
#include "NebulaSources.h"
#include "NebulaStars.h"
#include "NebulaEvolution.h"
#include "NebulaStateCodec.h"
#include "NebulaTypes.h"

class ModulationEngine
{
    using Move = nebula::Move;
    using Stars = nebula::Stars;
    using EvoLanes = nebula::EvoLanes;

public:
    static constexpr int kChunk = NebulaGrid::kChunk;
    static constexpr int kGain = ModFrame::kGain, kN = ModFrame::kN;
    static constexpr int kExSlots = 6;           // the slots an example can be tried in (1..6)
    // LFO Div (names in NebulaParams.h), in quarter notes: 1/16 .. 16/1, dotted and triplets.
    static constexpr int kLfoDivs = 15;
    static constexpr double kLfoDivBeats[kLfoDivs] = {
        0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 4.0 / 3.0, 2.0, 3.0, 4.0, 8.0, 16.0, 32.0, 64.0};
    static constexpr int kSrcWords = 11;         // one SrcState in words (the published snapshot)
    static constexpr size_t kSrcBytes = 44;      // one SrcState in the extra state
    static constexpr size_t kModBytes = 40;      // one ModState in the extra state

    // The modulator phases (cycles): everything needed to replay the LFOs and Gravity.
    struct ModState { double lfo[Move::kLfos] = {0, 0, 0, 0}; double grav = 0.0; };
    // The state of the sources that CAPTURE / RECALL and the project keep: the Lorenz point of Chaos, the Walk value /
    // its smoothed value / its step counter, the Vox LFO phase. (Follow is the bus level: it follows the sound, so it
    // has no state of its own to recall.)
    struct SrcState { double x = -6.0, y = -8.0, z = 22.0, vlfo = 0.0; float walk = 0.0f, walkS = 0.0f; uint32_t walkN = 0; };
    // The clock rates the Black Hole's time dilation scales (rates() as readParams() left them, dilate()).
    struct Rates { double lfo[Move::kLfos] = {0, 0, 0, 0}, grav = 0.0, vlfo = 0.0, evo = 0.0; };
    using EvoTick = Evolution::Tick;

    // What Nebula gives a control tick.
    struct Tick
    {
        bool advance = true;    // false only in reset(): the destinations from the current phases, the slews snap
        bool jump = false;      // an example on / off: glide over the phase jump (a state load: forceGlide())
        bool song = false;      // the MPC plays with a tempo: synced LFOs and the Tide follow the song position
        double ppq = 0.0;       // the song position at this tick (quarter notes)
        float wheel = 0.0f;     // the mod wheel target 0..1
        float steps = 0.0f;     // the Steps source 0..1 (the rhythm grid; 0 while unused)
        bool binOn = false;     // Binaural On: the front / back amount runs
    };

    void prepare(float sr)
    {
        sr_ = sr;
        xyCoef_ = 1.0f - std::exp(-(float)kChunk / (0.08f * sr_));      // ~80 ms XY pad glide
        glideDecay_ = std::exp(-(float)kChunk / (1.5f * sr_));          // ~1.5 s recall / load glide
        rearSlew_ = 1.0f - std::exp(-(float)kChunk / (0.05f * sr_));    // ~50 ms front / back slew
        modSlew_ = 1.0f - std::exp(-(float)kChunk / (0.010f * sr_));     // ~10 ms destination slew
        modSlewCut_ = 1.0f - std::exp(-(float)kChunk / (0.030f * sr_));  // ~30 ms for the cutoff
        flyDecay_ = std::exp(-(float)kChunk / (0.4f * sr_));            // ~0.4 s glide-out of a cut pass
        evo_.prepare(sr);
    }

    // ---- per block ------------------------------------------------------------------------------------------------
    // The evolution: Evo Speed, Randomness, Variation, Evo Freeze (returns the segment length in s); Orbit, Orbit Len,
    // Orbit Sync / Div (orbit = Orbit on and the transport playing).
    float readEvolution(const ParamSnapshot::Evo& e) { return evo_.read(e); }
    void readOrbit(const ParamSnapshot::Evo& e, float segLen, bool orbit, double bpm, double beatsPerBar)
    {
        evo_.readOrbit(e, segLen, orbit, bpm, beatsPerBar);
    }

    // LFO rates / shapes, the slots, the example on trial, the XY pad.
    void readRoutes(const ParamSnapshot::Mod& m, double bpm)
    {
        using mpc::dsp::clamp;
        for (int i = 0; i < Move::kLfos; ++i)
        {
            modShape_[i] = clamp(m.lfoShape[i], 0, 5);
            lfoSync_[i] = m.lfoSync[i];
            if (!lfoSync_[i])
            {
                const float hz = clamp(m.lfoRate[i], 0.002f, 5.0f);
                modInc_[i] = (double)hz * (double)kChunk / (double)sr_;
                modEdge_[i] = hz * 0.05f;   // ~50 ms soft edges
            }
            else
            {
                // One cycle = LFO Div of the MPC tempo (120 BPM if none). While the transport plays, tick() locks
                // the phase to the song position; stopped, it runs on at this rate from where it is.
                lfoBeats_[i] = kLfoDivBeats[clamp(m.lfoDiv[i], 0, kLfoDivs - 1)];
                const double hz = bpm / 60.0 / lfoBeats_[i];
                modInc_[i] = hz * (double)kChunk / (double)sr_;
                modEdge_[i] = (float)hz * 0.05f;
            }
        }
        for (int s = 0; s < Move::kSlots; ++s)
        {
            slotSrc_[s] = clamp(m.slotSrc[s], 0, Move::kSources - 1);
            slotDst_[s] = clamp(m.slotDst[s], 0, Move::kNumDest - 1);
            slotAmt_[s] = clamp(m.slotAmt[s] * 0.01f, -1.0f, 1.0f);
        }
        // An example is heard as it is whatever Morph does (Morph would fade a route its target does not have).
        if (const int ex = m.exSlot; ex >= 1 && ex <= kExSlots)
        {
            const int l = m.exLfo;
            slotAmt_[ex - 1] = clamp(m.exAmt * 0.01f, -1.0f, 1.0f);
            if (!lfoSync_[l])
            {
                const float hz = clamp(m.exRate, 0.002f, 5.0f);
                modInc_[l] = (double)hz * (double)kChunk / (double)sr_;
                modEdge_[l] = hz * 0.05f;
            }
        }
        // The XY pad positions (sources XY X / XY Y), glided in tick().
        xyT_[0] = clamp(m.xyX * 0.01f, 0.0f, 1.0f);
        xyT_[1] = clamp(m.xyY * 0.01f, 0.0f, 1.0f);
    }

    // The sources a route uses and their rates, the Tide, Gravity, the Flyby settings, the Express routes and their
    // smoothing, the macros. beatsPerBar: the time signature as the last block left it.
    void readSources(const ParamSnapshot::Mod& m, double bpm, double beatsPerBar)
    {
        using mpc::dsp::clamp;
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
            // Tide: only while a route uses it (else it rests at 0 and its phase at the start).
            const bool td = usesSource(Move::kSrcTide);
            if (!td) { tidePh_ = 0.0; tideVal_ = 0.0f; }
            tideOn_ = td;
            {
                static const int kTideBarN[7] = {0, 8, 16, 32, 64, 128, 256};
                const int tb = kTideBarN[clamp(m.tideBars, 0, 6)];
                const double bpb = beatsPerBar > 0.0 ? beatsPerBar : 4.0;
                tideSync_ = tb != 0;
                tideBeats_ = (double)std::max(1, tb) * bpb;
                const double sec = tideSync_ ? tideBeats_ * 60.0 / bpm : 60.0 * (double)clamp(m.tideTime, 1.0f, 60.0f);
                tideInc_ = (double)kChunk / ((double)sr_ * sec);
            }
            if (fl && !followOn_) followAcc_ = 0.0f;
            followOn_ = fl;
            if (!fl) follow_ = 0.0f;
            if (!wk) walk_ = walkS_ = 0.0f;
            vlfoPitchT_ = vp;
            const double chunkSec = (double)kChunk / (double)sr_;
            chaosDt_ = 0.5 * 0.4 * (double)clamp(m.chaosRate, 0.01f, 5.0f) * chunkSec;   // 2 Heun steps per chunk
            const float wr = clamp(m.walkRate, 0.01f, 5.0f);
            walkStep_ = 1.7f * std::sqrt(wr * (float)chunkSec);
            walkCoef_ = 1.0f - std::exp(-6.2832f * wr * 2.0f * (float)chunkSec);
            const float ft = clamp(m.followTime, 10.0f, 3000.0f) * 0.001f;
            followRel_ = 1.0f - std::exp(-(float)chunkSec / ft);
            followAtk_ = 1.0f - std::exp(-(float)chunkSec / (0.25f * ft));
            followShift_ = (clamp(m.followGain, 0.0f, 100.0f) - 50.0f) * 0.4f;   // +-20 dB
            vlfoInc_ = (double)clamp(m.vlfoRate, 0.02f, 10.0f) * chunkSec;
            f_.vlfoShape = clamp(m.vlfoShape, 0, 1);
        }
        gravity_ = clamp(m.gravity * 0.01f, 0.0f, 1.0f);
        gravInc_ = (double)kChunk / ((double)clamp(m.gravRate, 5.0f, 300.0f) * (double)sr_);
        flySrc_ = clamp(m.flySrc, 0, 2);
        flyNote_ = clamp(m.flyNote, 0, 127);

        // Express: routes and smoothing of pad pressure / mod wheel. POWER (Move::kPower) from pressure / the wheel
        // goes to exPow_ (unslewed) and the route itself to Off, so everything that reads exDst_ / exAmt_ sees a plain
        // route only. A mod slot or macro routed to POWER sums into cur[kPower] like any destination; tick() adds that
        // to the gesture.
        for (int r = 0; r < 4; ++r)
        {
            const int d = clamp(m.exDst[r], 0, (int)Move::kNumDest - 1);
            const float a = clamp(m.exDepth[r] * 0.01f, -1.0f, 1.0f);
            exPow_[r] = d == Move::kPower ? a : 0.0f;
            exDst_[r] = d == Move::kPower ? 0 : d;
            exAmt_[r] = d == Move::kPower ? 0.0f : a;
        }
        // Macros: value and routes (a route counts only with a destination and a depth).
        macroOn_ = false;
        for (int k = 0; k < 4; ++k)
        {
            macroVal_[k] = clamp(m.macro[k] * 0.01f, 0.0f, 1.0f);
            for (int r = 0; r < 3; ++r)
            {
                macroDst_[k][r] = clamp(m.macDst[k][r], 0, Move::kNumDest - 1);
                macroAmt_[k][r] = clamp(m.macAmt[k][r] * 0.01f, -1.0f, 1.0f);
                if (macroDst_[k][r] == 0) macroAmt_[k][r] = 0.0f;
                macroOn_ = macroOn_ || macroAmt_[k][r] != 0.0f;
            }
        }
        exCoef_ = 1.0f - std::exp(-(float)kChunk / (clamp(m.prsGlide, 10.0f, 3000.0f) * 0.001f * sr_));
    }

    // A mod slot plays source src (it has a destination and a depth).
    bool usesSource(int src) const
    {
        bool u = false;
        for (int s = 0; s < Move::kSlots; ++s)
            u = u || (slotSrc_[s] == src && slotAmt_[s] != 0.0f && slotDst_[s] != 0);
        return u;
    }

    // f(destination) for every route that acts: the slots with a source and a depth, the Express routes and the
    // macro routes with a depth (a destination may be 0 = none for a slot).
    template <class F> void forEachRoute(F&& f) const
    {
        for (int s = 0; s < Move::kSlots; ++s)
            if (slotSrc_[s] != 0 && slotAmt_[s] != 0.0f) f(slotDst_[s]);
        for (int r = 0; r < 4; ++r)
            if (exAmt_[r] != 0.0f) f(exDst_[r]);
        for (int k = 0; k < 4; ++k)
            for (int r = 0; r < 3; ++r)
                if (macroAmt_[k][r] != 0.0f) f(macroDst_[k][r]);
    }

    // The Black Hole's time dilation: the clocks as read (rates()) times tf.
    Rates rates() const
    {
        Rates r;
        for (int i = 0; i < Move::kLfos; ++i) r.lfo[i] = modInc_[i];
        r.grav = gravInc_; r.vlfo = vlfoInc_; r.evo = evo_.step();
        return r;
    }
    void dilate(const Rates& b, float tf)
    {
        evo_.setStep(b.evo * (double)tf);
        for (int i = 0; i < Move::kLfos; ++i) modInc_[i] = b.lfo[i] * (double)tf;
        gravInc_ = b.grav * (double)tf;
        vlfoInc_ = b.vlfo * (double)tf;
    }

    // ---- the evolution's requests and tick ----------------------------------------------------------------------
    // A press acts at the next control tick: capturing() / recalling() for the movement, the stars and the water,
    // evolve() clears them.
    void requestCapture() { evo_.requestCapture(); }
    void requestRecall() { evo_.requestRecall(); }
    void requestReEvolve() { evo_.requestReEvolve(); }
    void dropRequests() { evo_.dropRequests(); flyReq_ = false; }   // a reset / program change is no press
    bool capturing() const { return evo_.capturing(); }
    bool recalling() const { return evo_.recalling(); }
    bool orbiting() const { return evo_.orbiting(); }
    int orbitBars() const { return evo_.orbitBars(); }
    void forceGlide() { evo_.forceGlide(); }                         // a state load: glide over the jump
    // One evolution step (true: it captured).
    bool evolve(const EvoTick& t) { return evo_.tick(t, f_); }
    float seedRnd(int lane, int64_t j) const { return evo_.seedRnd(lane, j); }
    static float wowValue(float wow, float wowPh, float flPh) { return Evolution::wowValue(wow, wowPh, flPh); }

    // ---- per control tick ---------------------------------------------------------------------------------------
    // The matrix, Gravity and Flyby on the 32-sample grid. advance = false only in reset(): the destinations are
    // computed from the current phases and the slews snap to them.
    template <class P> void tick(P& p, const Tick& t)
    {
        using mpc::dsp::clamp;
        const bool advance = t.advance;
        bool jump = evo_.gliding() || t.jump;   // a state load, an example on / off
        if (advance)
        {
            if (evo_.capturing()) { modCap_ = mod_; srcCap_ = sources(); srcCapValid_ = true; }   // + the sources
            if (evo_.recalling())
            {
                mod_ = modCap_; jump = true;
                if (srcCapValid_) setSources(srcCap_);   // Chaos / Walk / Vox LFO replay from the moment
            }
            for (int i = 0; i < Move::kLfos; ++i)
            {
                if (lfoSync_[i] && t.song)
                {
                    // Tempo sync, transport playing: the phase (in cycles) is the song position over the division,
                    // so the same bar gives the same LFO value whatever the block size. Start / locate / loop jump:
                    // glide like a recall (tempo changes do not).
                    const double ph = t.ppq / lfoBeats_[i];
                    if (std::fabs(ph - (mod_.lfo[i] + modInc_[i])) > 0.01) jump = true;
                    mod_.lfo[i] = ph;
                    continue;
                }
                mod_.lfo[i] += modInc_[i];
                if (mod_.lfo[i] >= 1.0e9) mod_.lfo[i] -= 1.0e9;
            }
            mod_.grav += gravInc_;
            if (mod_.grav >= 1.0e9) mod_.grav -= 1.0e9;
            flyTick(p);
            sourceTick();   // Chaos / Walk / Follow / Vox LFO (only those a route uses)
        }

        float src[Move::kSources];
        src[0] = 0.0f;
        for (int i = 0; i < Move::kLfos; ++i) src[1 + i] = Move::lfo(i, modShape_[i], mod_.lfo[i], modEdge_[i]);
        Move::gravity(mod_.grav, src + 1 + Move::kLfos);
        // Chaos and Walk bipolar, Follow unipolar 0..1, Vox LFO bipolar (the global phase: a route to Pitch takes each
        // voice's own phase instead, see Nebula::updateVoiceControl()).
        src[Move::kSrcChaos] = chaosOn_ ? nebula::Sources::chaosValue(lzX_) : 0.0f;
        src[Move::kSrcWalk] = walkS_;
        src[Move::kSrcFollow] = follow_;
        src[Move::kSrcVlfo] = vlfoOn_ ? f_.vlfo(f_.vlfoPh) : 0.0f;
        // XY pad: unipolar 0..1, ~80 ms glide on the control grid (snapped on reset / load). At rest both are exactly
        // 0, so a route from them adds 0.
        for (int k = 0; k < 2; ++k)
        {
            float c = advance ? xyCur_[k] + xyCoef_ * (xyT_[k] - xyCur_[k]) : xyT_[k];
            if (std::fabs(xyT_[k] - c) < 1.0e-5f) c = xyT_[k];
            xyCur_[k] = c;
        }
        src[Move::kSrcXyX] = xyCur_[0];
        src[Move::kSrcXyY] = xyCur_[1];
        src[Move::kSrcSteps] = t.steps;   // the 16-step sequence, unipolar 0..1
        // Tide: one slow sine per Tide Time (free) or per Tide Bars of the song position while the MPC plays (like a
        // synced LFO: the same bar gives the same value). 0 while no route uses it (and it starts from 0).
        if (tideOn_)
        {
            if (advance)
            {
                if (tideSync_ && t.song) tidePh_ = t.ppq / tideBeats_;
                else tidePh_ += tideInc_;
                if (tidePh_ >= 1.0e9) tidePh_ -= 1.0e9;
            }
            const double f = tidePh_ - std::floor(tidePh_);
            tideVal_ = Stars::sine((float)f);
        }
        src[Move::kSrcTide] = tideVal_;
        float raw[kN] = {};
        for (int s = 0; s < Move::kSlots; ++s)
            if (slotSrc_[s] != 0 && slotDst_[s] != 0 && slotAmt_[s] != 0.0f
                && !(slotSrc_[s] == Move::kSrcVlfo && slotDst_[s] == Move::kPitch))
                raw[slotDst_[s]] += src[slotSrc_[s]] * slotAmt_[s];
        // Express: live pressure / wheel, smoothed (Press Glide). Unipolar 0..1 sources.
        if (advance)
        {
            prsCur_ += exCoef_ * (p.pressure() - prsCur_);
            whlCur_ += exCoef_ * (t.wheel - whlCur_);
            if (prsCur_ < 1.0e-6f) prsCur_ = 0.0f;
            if (whlCur_ < 1.0e-6f) whlCur_ = 0.0f;
        }
        float power = 0.0f;
        for (int r = 0; r < 4; ++r)
        {
            const float v = r < 2 ? prsCur_ : whlCur_;
            if (exDst_[r] != 0 && exAmt_[r] != 0.0f && v != 0.0f) raw[exDst_[r]] += v * exAmt_[r];
            if (exPow_[r] != 0.0f && v != 0.0f) power += v * exPow_[r];   // POWER
        }
        // POWER: one gesture for the brass swell. At 100 %: cutoff +1.5 octaves, detune x1.7, level +1.9 dB (the bus
        // gain), and through Nebula::readParams() Tape Drive +30 and Ensemble mix +35 (per block). Negative depth = the
        // other way. Through the usual route slew; 0 (no route, no pressure) adds nothing. The mod slots and macros
        // routed to POWER add their slewed sum from the last tick (one chunk late).
        if (f_.cur[Move::kPower] != 0.0f) power += f_.cur[Move::kPower];
        power = clamp(power, -1.0f, 1.5f);
        f_.power = power;
        if (power != 0.0f)
        {
            raw[Move::kCutoff] += 0.5f * power;
            raw[Move::kDetune] += 0.5f * power;
            raw[kGain] += 0.25f * power;
        }
        // Macros: knob x depth into each route's destination (slewed below like every route).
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
        p.bedMod(raw);   // DUO's BED: Drama, a new chord's bloom, Make Room
        // Flyby (a cut pass glides out through flyOff_).
        raw[Move::kPitch] += (fly_.cents + flyOff_[0]) * (1.0f / 200.0f);
        raw[Move::kPan] += fly_.pan + flyOff_[1];
        raw[kGain] += fly_.swell + flyOff_[2];
        raw[Move::kRevSend] += (fly_.rev + flyOff_[3]) * 2.0f;

        // Recall / state load: glide over the phase jump (~1.5 s); then a ~10 ms slew.
        float* cur = f_.cur;
        for (int k = 1; k < kN; ++k)
        {
            float o = modOff_[k] * glideDecay_;
            if (jump && modInit_) o += modPrev_[k] - raw[k];
            if (std::fabs(o) < 1.0e-6f) o = 0.0f;
            modOff_[k] = o;
            modPrev_[k] = raw[k];
            const float tg = raw[k] + o;
            const float sl = k == Move::kCutoff ? modSlewCut_ : modSlew_;
            float c = advance ? cur[k] + sl * (tg - cur[k]) : tg;
            if (std::fabs(tg - c) < 1.0e-6f) c = tg;
            cur[k] = c;
        }
        modInit_ = true;

        f_.cents = clamp(cur[Move::kPitch] * 200.0f, -1200.0f, 1200.0f);
        f_.detMul = cur[Move::kDetune] != 0.0f ? std::exp2(clamp(cur[Move::kDetune] * 1.5f, -3.0f, 3.0f)) : 1.0f;
        // Cutoff: also rate-limited (0.05 oct per 32 samples, 6 oct in ~0.1 s), because the voice filters are retuned
        // once per 32-sample chunk and big steps there would click.
        const float cutT = clamp(cur[Move::kCutoff] * 3.0f, -6.0f, 6.0f);
        f_.cut = advance ? clamp(cutT, f_.cut - 0.05f, f_.cut + 0.05f) : cutT;
        f_.reso = cur[Move::kReso] * 0.5f;
        f_.pan0 = f_.pan1; f_.wid0 = f_.wid1; f_.gain0 = f_.gain1;
        f_.pan1 = clamp(cur[Move::kPan], -1.0f, 1.0f);
        // Binaural front / back: how far behind the head the drone is. Gravity's planet 2 (the pan planet) is behind
        // on the half of its orbit where its quarter-turn axis is negative; a Flyby recedes behind after its closest
        // point. Pan routes stay in front (they carry no depth). Slewed ~50 ms; only while Binaural is On (else it
        // rests at 0).
        if (t.binOn)
        {
            float rear = fly_.rear;
            if (gravity_ > 0.0f)
            {
                const float c = Move::planetCos(mod_.grav / Move::kRatio2, 0.31f);
                if (c < 0.0f) rear -= c * gravity_;
            }
            rear = clamp(rear, 0.0f, 1.0f);
            f_.rear = advance ? f_.rear + rearSlew_ * (rear - f_.rear) : rear;
            if (std::fabs(rear - f_.rear) < 1.0e-5f) f_.rear = rear;
        }
        else f_.rear = 0.0f;
        f_.wid1 = clamp(1.0f + cur[Move::kWidth], 0.0f, 2.0f);
        f_.gain1 = clamp(1.0f + cur[kGain], 0.1f, 2.0f);
        if (!advance) { f_.pan0 = f_.pan1; f_.wid0 = f_.wid1; f_.gain0 = f_.gain1; }
    }

    // The Follow source's input: the synth bus (drone + layers, before the FX), summed sample by sample (the same
    // whatever the block). Only while a route uses Follow (followOn()).
    void follow(const float* outL, const float* outR, int from, int n)
    {
        if (outR != outL) for (int i = 0; i < n; ++i) followAcc_ += outL[from + i] * outL[from + i] + outR[from + i] * outR[from + i];
        else for (int i = 0; i < n; ++i) followAcc_ += 2.0f * outL[from + i] * outL[from + i];
    }

    // ---- reset, Flyby, state --------------------------------------------------------------------------------------
    // A hard reset: no Flyby pass, the slews from the next tick, the sources from their start (unless keepSources:
    // a project that saved them was just adopted).
    void hardReset(bool keepSources)
    {
        flyOn_ = false; flyP_ = 0.0f; flyCount_ = 0; fly_ = Move::Fly();
        for (auto& o : flyOff_) o = 0.0f;
        modInit_ = false;
        for (auto& o : modOff_) o = 0.0f;
        if (!keepSources) setSources(SrcState());
        followAcc_ = follow_ = 0.0f; f_.vlfoPitch = vlfoPitchT_;
    }
    void resetTide() { tidePh_ = 0.0; tideVal_ = 0.0f; }
    void resetLanes() { evo_.resetLanes(f_); }   // the lanes start where they are, the recall glides end

    void requestFly() { flyReq_ = true; }
    int flySrc() const { return flySrc_; }       // 0 Button, 1 Note, 2 Both
    int flyNote() const { return flyNote_; }     // the trigger note (Flyby Note)
    bool followOn() const { return followOn_; }

    const ModFrame& frame() const { return f_; }

    // The evolution's capture and a loaded evolution state (has = the project has one, else the start, no capture).
    bool evoCaptured() const { return evo_.captured(); }
    const EvoState& evoCapture() const { return evo_.capture(); }
    uint32_t captureHash() const { return evo_.captureHash(); }
    void adoptEvolution(bool has, const EvoState& live, bool capValid, const EvoState& cap, uint32_t hash)
    {
        evo_.adopt(f_, has, live, capValid, cap, hash);
    }

    const ModState& state() const { return mod_; }
    const ModState& captured() const { return modCap_; }
    void setState(const ModState& live, const ModState& cap) { mod_ = live; modCap_ = cap; }
    void restartLfo(int i) { mod_.lfo[i] = 0.0; }   // an example: from the start of its shape
    SrcState sources() const
    {
        SrcState s;
        s.x = lzX_; s.y = lzY_; s.z = lzZ_; s.vlfo = f_.vlfoPh; s.walk = walk_; s.walkS = walkS_; s.walkN = walkN_;
        return s;
    }
    void setSources(const SrcState& s)
    {
        lzX_ = s.x; lzY_ = s.y; lzZ_ = s.z; f_.vlfoPh = s.vlfo; walk_ = s.walk; walkS_ = s.walkS; walkN_ = s.walkN;
    }
    // valid: a capture with sources (a capture from before the sources were kept has none: RECALL leaves them running).
    const SrcState& capturedSources() const { return srcCap_; }
    bool sourcesCaptured() const { return srcCapValid_; }
    void setCapturedSources(bool valid, const SrcState& s) { srcCapValid_ = valid; srcCap_ = s; }

    // ModState <-> words / bytes: f64 lfo[4], f64 gravity (cycles).
    static void packMod(const ModState& m, uint32_t* w)
    {
        for (int i = 0; i < 5; ++i)
        {
            const double d = i < Move::kLfos ? m.lfo[i] : m.grav;
            uint64_t b; std::memcpy(&b, &d, 8);
            w[2 * i] = (uint32_t)b; w[2 * i + 1] = (uint32_t)(b >> 32);
        }
    }
    static void readMod(const uint8_t* p, ModState& m)
    {
        for (int i = 0; i < 5; ++i)
        {
            const uint64_t b = (uint64_t)StateCodec::get32(p + 8 * i) | ((uint64_t)StateCodec::get32(p + 8 * i + 4) << 32);
            double d; std::memcpy(&d, &b, 8);
            if (!std::isfinite(d) || d < 0.0 || d > 1.0e9) d = 0.0;
            (i < Move::kLfos ? m.lfo[i] : m.grav) = d;
        }
    }
    // SrcState <-> words / bytes: f64 x, y, z, Vox LFO phase, f32 walk, walkS, u32 walk counter.
    static void packSrc(const SrcState& s, uint32_t* w)
    {
        StateCodec::packF64(s.x, w); StateCodec::packF64(s.y, w + 2); StateCodec::packF64(s.z, w + 4); StateCodec::packF64(s.vlfo, w + 6);
        std::memcpy(&w[8], &s.walk, 4); std::memcpy(&w[9], &s.walkS, 4); w[10] = s.walkN;
    }
    static bool readSrc(const uint8_t* p, SrcState& s)
    {
        auto f64 = [&](const uint8_t* q, double& d)
        {
            const uint64_t b = (uint64_t)StateCodec::get32(q) | ((uint64_t)StateCodec::get32(q + 4) << 32);
            std::memcpy(&d, &b, 8);
            return std::isfinite(d);
        };
        SrcState t;
        bool ok = f64(p, t.x) && f64(p + 8, t.y) && f64(p + 16, t.z) && f64(p + 24, t.vlfo);
        ok = ok && std::fabs(t.x) <= 100.0 && std::fabs(t.y) <= 100.0 && std::fabs(t.z) <= 200.0 && t.vlfo >= 0.0 && t.vlfo < 1.0e6;
        const uint32_t a = StateCodec::get32(p + 32), b = StateCodec::get32(p + 36);
        std::memcpy(&t.walk, &a, 4); std::memcpy(&t.walkS, &b, 4);
        ok = ok && std::isfinite(t.walk) && std::isfinite(t.walkS) && std::fabs(t.walk) <= 1.0f && std::fabs(t.walkS) <= 1.0f;
        t.walkN = StateCodec::get32(p + 40);
        if (ok) s = t;
        return ok;
    }

private:
    // The sources, once per 32-sample chunk (before the matrix sums them). Each runs only while a route uses it
    // (nothing per sample, nothing at all when unused):
    //   Chaos  = the x of a Lorenz attractor (sigma 10, rho 28, beta 8/3; Heun steps, Chaos Rate = time scale): smooth,
    //            never repeating, bounded (|x| < 20 -> /19, clamped).
    //   Walk   = a random walk reflected at +-1 (steps from a hash of a counter, Walk Rate = speed), smoothed by a
    //            one-pole at the same rate: wandering, never jumping.
    //   Follow = the synth bus level (drone + layers, before the FX), mean square per chunk -> dB -> 0..1 (Follow Gain
    //            50 %: -60 dBFS = 0, -12 dBFS = 1), attack Follow Time / 4, release Follow Time.
    //   Vox LFO = a sine / triangle at VLFO Rate; voices take it at their own phase (note x golden ratio) for Pitch,
    //            the other destinations get the global phase.
    // The Chaos / Walk maths are NebulaSources.h's (shared with Nebula FX).
    void sourceTick()
    {
        using mpc::dsp::clamp;
        if (chaosOn_) nebula::Sources::lorenz(lzX_, lzY_, lzZ_, chaosDt_, 2);
        if (walkOn_) nebula::Sources::walk(walk_, walkS_, walkN_, walkStep_, walkCoef_);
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
            f_.vlfoPh += vlfoInc_;
            if (f_.vlfoPh >= 1.0e6) f_.vlfoPh -= 1.0e6;
        }
        f_.vlfoPitch += modSlew_ * (vlfoPitchT_ - f_.vlfoPitch);
        if (std::fabs(vlfoPitchT_ - f_.vlfoPitch) < 1.0e-6f) f_.vlfoPitch = vlfoPitchT_;
    }

    // Flyby pass: progress on the 32-sample grid; the settings are taken when the pass starts.
    template <class P> void flyTick(P& p)
    {
        using mpc::dsp::clamp;
        for (auto& o : flyOff_) { o *= flyDecay_; if (std::fabs(o) < 1.0e-6f) o = 0.0f; }
        if (flyReq_)
        {
            flyReq_ = false;
            if (flyOn_)
            {
                flyOff_[0] += fly_.cents; flyOff_[1] += fly_.pan;
                flyOff_[2] += fly_.swell; flyOff_[3] += fly_.rev;
            }
            const float sp = clamp(p.flySpeed() * 0.01f, 0.0f, 1.0f);
            const float di = clamp(p.flyDist() * 0.01f, 0.0f, 1.0f);
            const float dur = 30.0f * std::pow(0.1f, sp);           // 30 s .. 3 s
            flyInc_ = (float)kChunk / (dur * sr_);
            flyP_ = 0.0f;
            flyOn_ = true;
            flyD_ = 0.12f + 0.88f * di;
            flyDist01_ = di;
            flyBeta_ = 0.025f + 0.1f * sp;                         // up to ~2 semitones
            switch (clamp(p.flyDir(), 0, 3))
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

    float sr_ = 44100.0f;
    float modSlew_ = 0.07f, modSlewCut_ = 0.03f, xyCoef_ = 0.3f, rearSlew_ = 0.05f, flyDecay_ = 0.99f, glideDecay_ = 0.999f;

    ModFrame f_;                                // the output (also the slews' and the evolution's live state)
    Evolution evo_;
    // LFOs, Gravity, the slots.
    ModState mod_, modCap_;
    bool modInit_ = false;
    int modShape_[Move::kLfos] = {}, slotSrc_[Move::kSlots] = {}, slotDst_[Move::kSlots] = {};
    double modInc_[Move::kLfos] = {}, gravInc_ = 0.0;
    float modEdge_[Move::kLfos] = {}, slotAmt_[Move::kSlots] = {}, gravity_ = 0.0f;
    bool lfoSync_[Move::kLfos] = {};            // tempo sync: LFO n synced, its division (quarter notes)
    double lfoBeats_[Move::kLfos] = {4.0, 4.0, 4.0, 4.0};
    float modOff_[kN] = {}, modPrev_[kN] = {};  // the glide over a jump, the last raw sums
    // Sources (not part of CAPTURE / RECALL unless srcCapValid_).
    SrcState srcCap_;
    bool srcCapValid_ = false;
    bool chaosOn_ = false, walkOn_ = false, followOn_ = false, vlfoOn_ = false;
    double lzX_ = -6.0, lzY_ = -8.0, lzZ_ = 22.0, chaosDt_ = 0.0;
    float walk_ = 0.0f, walkS_ = 0.0f, walkStep_ = 0.0f, walkCoef_ = 0.0f;
    uint32_t walkN_ = 0;
    float followAcc_ = 0.0f, follow_ = 0.0f, followAtk_ = 0.0f, followRel_ = 0.0f, followShift_ = 0.0f;
    double vlfoInc_ = 0.0;
    float vlfoPitchT_ = 0.0f;                   // depth of the Vox LFO -> Pitch routes (the target of f_.vlfoPitch)
    bool tideOn_ = false, tideSync_ = false;
    double tidePh_ = 0.0, tideInc_ = 0.0, tideBeats_ = 32.0;
    float tideVal_ = 0.0f;
    // XY pad: the positions 0..1 read per block, glided on the control grid.
    float xyT_[2] = {0.0f, 0.0f}, xyCur_[2] = {0.0f, 0.0f};
    // Express: pressure / wheel smoothed, the routes, POWER's depth per route.
    float prsCur_ = 0.0f, whlCur_ = 0.0f;
    float exAmt_[4] = {}, exCoef_ = 0.25f, exPow_[4] = {};
    int exDst_[4] = {};
    // Macros: knob value and three routes each.
    float macroVal_[4] = {}, macroAmt_[4][3] = {};
    int macroDst_[4][3] = {};
    bool macroOn_ = false;
    // Flyby.
    int flySrc_ = 0, flyNote_ = 36;
    uint32_t flyCount_ = 0;
    bool flyOn_ = false, flyReq_ = false;
    float flyP_ = 0.0f, flyInc_ = 0.0f, flyD_ = 0.5f, flyDist01_ = 0.4f, flyBeta_ = 0.05f, flyDir_ = 1.0f;
    float flyOff_[4] = {};
    Move::Fly fly_;
};
