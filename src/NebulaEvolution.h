// Nebula - Evolution, the ModulationEngine's support class: the eight evolution lanes (lane math in NebulaEvolve.h),
// their clock (Evo Speed, or the song position with Orbit / Orbit Sync), the filter LFO, wow and flutter phases, and
// CAPTURE / RECALL / RE-EVOLVE of the whole trajectory.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// The live state (EvoState: seed, generation, clock, phases), the lanes and the recall glides are written into the
// engine's ModFrame (they are read from there); the capture and the requests are this class's own. A request is set
// by a press (Nebula::handleEvoControls()) and acts at the next control tick: the movement tick and the stars / water
// read capturing() / recalling(), tick() clears them. The evolved voice targets (cutoff, wave position, detune, noise)
// stay with the voice code: it reads the lanes.
// Includes no engine.
#pragma once

#include <cmath>
#include <cstdint>
#include "dsp/math.h"
#include "NebulaEvolve.h"
#include "NebulaTypes.h"

class Evolution
{
    using EvoLanes = nebula::EvoLanes;

public:
    static constexpr int kChunk = NebulaGrid::kChunk;
    static constexpr int kLanes = ModFrame::kLanes;
    // Orbit Div: bars of the MPC time signature.
    static constexpr int kOrbDivs = 8;
    static constexpr int kOrbDivBars[kOrbDivs] = {1, 2, 3, 4, 6, 8, 12, 16};

    // What Nebula gives a tick.
    struct Tick
    {
        bool advance = true;        // false only in reset()
        double ppq = 0.0;           // the song position at this tick (quarter notes)
        double ppqPerSample = 0.0;
        double beatsPerBar = 4.0;
        float lfoInc = 0.0f;        // the filter LFO's step per tick (cycles)
        float wow = 0.0f;           // Wow (the recall keeps the wow output continuous)
        bool dilate = false;        // the Black Hole is applied: wow / flutter run at tf
        float tf = 1.0f;
        uint32_t hash = 0;          // the sound's hash now (a capture keeps it)
    };

    void prepare(float sr)
    {
        sr_ = sr;
        glideDecay_ = std::exp(-(float)kChunk / (1.5f * sr_));          // ~1.5 s evolution glide
    }

    static float wowValue(float wow, float wowPh, float flPh)
    {
        return wow * (14.0f * mpc::dsp::fastSin01(wowPh) + 2.5f * mpc::dsp::fastSin01(flPh));
    }

    // ---- per block ------------------------------------------------------------------------------------------------
    // Evo Speed, Randomness, Variation, Evo Freeze. Returns the segment length in seconds (for the orbit).
    float read(const ParamSnapshot::Evo& e)
    {
        using mpc::dsp::clamp;
        const float segLen = 120.0f * std::pow(60.0f, -clamp(e.speed * 0.01f, 0.0f, 1.0f));   // s
        evoStep_ = (double)kChunk / ((double)segLen * (double)sr_);
        lanes_.randomness = clamp(e.randomness * 0.01f, 0.0f, 1.0f);
        lanes_.setVariation(clamp(e.variation * 0.01f, 0.0f, 1.0f));
        freeze_ = e.freeze;
        return segLen;
    }

    // Orbit: the evolution clock from the song position while the transport plays (orbit = Orbit on and playing).
    // Orbit Sync: one evolution segment = Orbit Div bars of the tempo instead of Evo Speed; with Orbit on, a whole
    // number of segments per orbit (at least 2, like the free orbit).
    void readOrbit(const ParamSnapshot::Evo& e, float segLen, bool orbit, double bpm, double beatsPerBar)
    {
        using mpc::dsp::clamp;
        static const int kBars[8] = {4, 8, 12, 16, 24, 32, 48, 64};
        orbitBars_ = kBars[clamp(e.orbitLen, 0, 7)];
        orbitK_ = (int)std::lround((double)orbitBars_ * 2.0 / (double)segLen);   // 2 s = one 4/4 bar at 120 BPM
        if (orbitK_ < 2) orbitK_ = 2;
        if (e.orbSync)
        {
            const double bars = (double)kOrbDivBars[clamp(e.orbDiv, 0, kOrbDivs - 1)];
            evoStep_ = (double)kChunk * bpm / (60.0 * bars * beatsPerBar * (double)sr_);
            orbitK_ = (int)std::lround((double)orbitBars_ / bars);
            if (orbitK_ < 2) orbitK_ = 2;
        }
        if (orbit != orbitActive_) forceGlide_ = true;
        orbitActive_ = orbit;
    }

    double step() const { return evoStep_; }                    // the clock's step per tick (segments)
    void setStep(double s) { evoStep_ = s; }                    // the Black Hole's time dilation

    // ---- requests -------------------------------------------------------------------------------------------------
    void requestCapture() { captureReq_ = true; }
    void requestRecall() { recallReq_ = true; }
    void requestReEvolve() { reEvolveReq_ = true; }
    void dropRequests() { captureReq_ = recallReq_ = reEvolveReq_ = false; }
    bool capturing() const { return captureReq_; }
    bool recalling() const { return recallReq_ && (capValid_ || captureReq_); }   // ... and there is a capture
    void forceGlide() { forceGlide_ = true; }                   // a state load: glide over the jump
    bool gliding() const { return forceGlide_; }
    bool orbiting() const { return orbitActive_; }               // Orbit: the clock follows the song position
    int orbitBars() const { return orbitBars_; }                 // the Orbit cycle (bars)

    // ---- per control tick -----------------------------------------------------------------------------------------
    // One evolution step on the 32-sample grid. Returns true when it captured.
    bool tick(const Tick& in, ModFrame& f)
    {
        using mpc::dsp::clamp;
        using mpc::dsp::fastSin01;
        EvoState& evo = f.evo;
        bool captured = false;
        bool jump = forceGlide_;
        forceGlide_ = false;
        if (in.advance)
        {
            if (captureReq_)
            {
                captureReq_ = false;
                cap_ = evo; capHash_ = in.hash; capValid_ = true;
                captured = true;
            }
            if (recallReq_)
            {
                recallReq_ = false;
                if (capValid_)
                {
                    // Phases jump to the captured ones; offsets keep the outputs continuous.
                    f.lfoOff += fastSin01(evo.filtPh) - fastSin01(cap_.filtPh);
                    f.wowOff += wowValue(in.wow, evo.wowPh, evo.flPh) - wowValue(in.wow, cap_.wowPh, cap_.flPh);
                    evo = cap_;
                    jump = true;
                }
            }
            if (reEvolveReq_)
            {
                reEvolveReq_ = false;
                ++evo.gen;
                evo.varSeed = EvoLanes::nextSeed(evo.varSeed, evo.gen);
                jump = true;
            }
            if (!freeze_)
            {
                if (orbitActive_)
                {
                    const double cyc = in.ppq / (in.beatsPerBar * (double)orbitBars_);
                    evo.t = (cyc - std::floor(cyc)) * (double)orbitK_;
                }
                else evo.t += evoStep_;
            }
            if (orbitActive_)
            {
                // Orbit: the filter LFO phase also follows the song position within the orbit.
                const double len = in.beatsPerBar * (double)orbitBars_;
                const double sec = (in.ppq - std::floor(in.ppq / len) * len) / (in.ppqPerSample * (double)sr_);
                const double cyc = sec * (double)in.lfoInc * (double)sr_ / (double)kChunk;
                const float ph = (float)(cyc - std::floor(cyc));
                float expect = evo.filtPh + in.lfoInc; if (expect >= 1.0f) expect -= 1.0f;
                float dph = std::fabs(ph - expect); if (dph > 0.5f) dph = 1.0f - dph;
                if (dph > 1.0e-3f) f.lfoOff += fastSin01(evo.filtPh) - fastSin01(ph);   // locate / wrap: glide
                evo.filtPh = ph < 1.0f ? ph : 0.0f;
            }
            else { evo.filtPh += in.lfoInc; if (evo.filtPh >= 1.0f) evo.filtPh -= 1.0f; }
            float wi = 0.55f * (float)kChunk / sr_, fi = 6.3f * (float)kChunk / sr_;
            if (in.dilate) { wi *= in.tf; fi *= in.tf; }   // Black Hole time dilation
            evo.wowPh += wi; if (evo.wowPh >= 1.0f) evo.wowPh -= 1.0f;
            evo.flPh += fi; if (evo.flPh >= 1.0f) evo.flPh -= 1.0f;
            f.lfoOff *= glideDecay_; if (std::fabs(f.lfoOff) < 1.0e-6f) f.lfoOff = 0.0f;
            f.wowOff *= glideDecay_; if (std::fabs(f.wowOff) < 1.0e-5f) f.wowOff = 0.0f;
        }
        const int K = orbitActive_ ? orbitK_ : 0;
        if (K != lastK_) { jump = true; lastK_ = K; }
        lanes_.varSeed = evo.varSeed; lanes_.gen = evo.gen;
        for (int l = 0; l < kLanes; ++l)
        {
            const float raw = lanes_.raw(l, evo.t, K);
            if (!lanesInit_) prevRaw_[l] = raw;
            float g = glide_[l] * glideDecay_;
            const float d = raw - prevRaw_[l];
            // Natural motion is < 0.003 per tick; anything bigger is a jump: glide over it.
            if (jump || std::fabs(d) > 0.006f) g -= d;
            if (std::fabs(g) < 1.0e-6f) g = 0.0f;
            glide_[l] = g;
            prevRaw_[l] = raw;
            f.lane[l] = clamp(raw + g, -1.0f, 1.0f);
        }
        lanesInit_ = true;
        return captured;
    }

    // The step's random number of a lane (harmony; seeded like the lanes).
    float seedRnd(int lane, int64_t j) const { return lanes_.seedRnd(lane, j); }

    // A hard reset: the lanes start where they are (no glide), the recall glides end.
    void resetLanes(ModFrame& f)
    {
        lanesInit_ = false;
        for (auto& g : glide_) g = 0.0f;
        f.lfoOff = f.wowOff = 0.0f;
    }

    // ---- state ----------------------------------------------------------------------------------------------------
    bool captured() const { return capValid_; }
    const EvoState& capture() const { return cap_; }
    uint32_t captureHash() const { return capHash_; }
    // A loaded state: has = the project has an evolution state (else the start, no capture).
    void adopt(ModFrame& f, bool has, const EvoState& live, bool capValid, const EvoState& cap, uint32_t hash)
    {
        if (has)
        {
            f.evo = live;
            capValid_ = capValid;
            if (capValid_) { cap_ = cap; capHash_ = hash; }
        }
        else
        {
            f.evo = EvoState();
            capValid_ = false;
        }
    }

private:
    float sr_ = 44100.0f, glideDecay_ = 0.999f;
    EvoState cap_;
    bool capValid_ = false;
    uint32_t capHash_ = 0;
    double evoStep_ = 0.0;
    EvoLanes lanes_;
    bool freeze_ = false, orbitActive_ = false, forceGlide_ = false, lanesInit_ = false;
    int orbitBars_ = 16, orbitK_ = 16, lastK_ = 0;
    float prevRaw_[kLanes] = {}, glide_[kLanes] = {};
    bool captureReq_ = false, recallReq_ = false, reEvolveReq_ = false;
};
