// Nebula - the control-tick work of class Nebula that no engine owns yet: the evolution lanes and CAPTURE / RECALL /
// RE-EVOLVE, the movement tick (the ModulationEngine's, with what it gets from Nebula), the Constellation stars, the
// layers' key and clock ticks (Water, Cosmos, Sky, City), the rhythm grid, harmony and the stage snapshots.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header: Nebula.cpp includes it after
// the class definition.
#pragma once

// ---- evolution engine (lane math in NebulaEvolve.h) ---------------------------
// Edge-triggered CAPTURE / RECALL / RE-EVOLVE (every press acts) and the recall status.
inline void Nebula::handleEvoControls()
{
    const bool c = snap_.buttons.capture, r = snap_.buttons.recall, e = snap_.buttons.reEvolve;
    if (c != lastCapBtn_) { lastCapBtn_ = c; mod_.requestCapture(); }
    if (r != lastRecBtn_) { lastRecBtn_ = r; mod_.requestRecall(); }
    if (e != lastReEvoBtn_) { lastReEvoBtn_ = e; mod_.requestReEvolve(); }
    const bool f = snap_.buttons.fly;
    if (f != lastFlyBtn_) { lastFlyBtn_ = f; if (mod_.flySrc() != 1) mod_.requestFly(); }
    curHash_ = soundHashCached();
    const int status = !mod_.evoCaptured() ? 0 : (curHash_ == mod_.captureHash() ? 1 : 2);
    statusSnap_.store(status, std::memory_order_relaxed);
    // 1.23: MUT BACK / FWD value texts (Mutator::latchTexts()).
    mut_.latchTexts();
}

// ---- evolution (ModulationEngine: Evolution, NebulaEvolution.h) -------------------------------------------------
// One evolution step on the 32-sample grid (advance = false only in reset()), then the voice targets that follow the
// lanes.
inline void Nebula::evolveTick(bool advance)
{
    ModulationEngine::EvoTick t;
    t.advance = advance;
    t.ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
    t.ppqPerSample = ppqPerSample_;
    t.beatsPerBar = beatsPerBar_;
    t.lfoInc = lfoInc_;
    t.wow = vc_.wow;
    t.dilate = bh_.on;   // Black Hole time dilation
    t.tf = bh_.tf;
    t.hash = curHash_;
    if (mod_.evolve(t)) statusSnap_.store(1, std::memory_order_relaxed);

    const float* lane = mod_.frame().lane;
    // Targets that follow the lanes (smoothed again at chunk rate in controlTick).
    const float dep = depth_, harm = depth_ * (1.0f - stab_), mov = depth_ * movement_;
    vc_.cutLogT = clamp(cutLogBase_ + lane[0] * 1.25f * dep, 4.9f, 14.2f);
    vc_.pos1T = wave1_ + clamp(morph1_ + lane[1] * 0.6f * dep, 0.0f, 1.0f);
    vc_.pos2T = wave2_ + clamp(morph2_ + lane[2] * 0.6f * dep, 0.0f, 1.0f);
    vc_.cents1T = cents1Base_;
    vc_.cents2T = cents2Base_ + lane[5] * 9.0f * harm;
    vc_.noiseT = noiseBase_ * clamp(1.0f + 0.6f * lane[7] * mov, 0.0f, 2.0f);
}

// ---- movement (ModulationEngine, NebulaModulation.h) -------------------------------------------------------------
// The mod matrix, Gravity and Flyby on the 32-sample grid. advance = false only in reset(): the destinations are
// computed from the current phases and the slews snap to them. Runs before evolveTick(), which clears the CAPTURE /
// RECALL requests and the state-load glide.
inline void Nebula::modTick(bool advance)
{
    ModulationEngine::Tick t;
    t.advance = advance;
    if (exGlide_.load(std::memory_order_relaxed)) { exGlide_.store(false, std::memory_order_relaxed); t.jump = true; }   // an example on / off
    t.song = starSong_ && ppqPerSample_ > 0.0;
    t.ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
    t.wheel = vox_.wheel();
    t.steps = rhythm_.seqVal;   // the 16-step sequence (rhythmTick(); 0 while unused)
    t.binOn = binOn_;
    ModPort p{*this};
    mod_.tick(p, t);
}

// ---- Constellation (voice and step math in NebulaStars.h) ------------------------------
// Step clock and star triggers on the 32-sample grid. Runs before evolveTick(), which
// clears the CAPTURE / RECALL requests. Touches no audio and no shared state, so with
// CONSTELL off and no star ringing the output is exactly that of Phase 5.
inline void Nebula::starTick()
{
    if (mod_.capturing()) stars_.clockCap = stars_.clock;
    if (mod_.recalling())
    {
        stars_.clock = stars_.clockCap;
        stars_.last = (int64_t)std::floor(stars_.clock.pos);   // the recalled step has already played
    }
    const double stepSmp = std::max(stars_.sec * (double)sr_, (double)kChunk);
    const int src = (mod_.orbiting() || (stars_.sync && starSong_)) && ppqPerSample_ > 0.0 ? (mod_.orbiting() ? 2 : 1) : 0;
    if (src != 0)
    {
        // From the song position: the same bar (or orbit position) plays the same stars.
        // The tiny offset keeps a step boundary that falls exactly on a 32-sample tick on
        // the same side whatever the host's block size (the position is summed per block).
        const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
        if (src == 2)
        {
            const double len = beatsPerBar_ * (double)mod_.orbitBars();
            const double in = ppq - std::floor(ppq / len) * len;
            stars_.clock.pos = (stars_.sync ? in / stars_.beats : in / (ppqPerSample_ * stepSmp)) + 1.0e-7;
        }
        else stars_.clock.pos = ppq / stars_.beats + 1.0e-7;
    }
    else
    {
        stars_.clock.pos += (double)kChunk / stepSmp;
        if (stars_.clock.pos >= 1.0e11) stars_.clock.pos -= 1.0e11;
    }
    const int64_t k = (int64_t)std::floor(stars_.clock.pos);
    if (src != stars_.src)
    {
        // The clock now follows the song (play pressed, Orbit on): a step that has just
        // begun (play from a bar start) still plays; one already under way waits.
        if (src != 0)
        {
            const double chunkSteps = src == 2 && !stars_.sync ? (double)kChunk / stepSmp
                                                             : (double)kChunk * ppqPerSample_ / stars_.beats;
            stars_.last = (stars_.clock.pos - (double)k) < 1.5 * chunkSteps ? k - 1 : k;
        }
        stars_.src = src;
    }
    if (k != stars_.last)
    {
        stars_.last = k;
        if (stars_.on && rhythm_.eucStars == 0) starTrigger(k);
    }
    // 1.61 Euc Stars: a star on every hit of the Euclidean pattern (Step Chance / Human thin and loosen
    // them; Star Density is not used); the star clock above still runs (CAPTURE / RECALL, back to Off).
    if (rhythm_.eucStars != 0 && rhythm_.fire && stars_.on && Rhythm::euclid(rhythm_.k, rhythm_.eucStars, rhythm_.grid.steps, rhythm_.eucRot))
        starTrigger(rhythm_.k + (int64_t(1) << 40), rhythm_.fireLvl, true);

    // Level: ~30 ms glide, then a linear ramp across the chunk in the render.
    stars_.lvl += ctrlCoef_ * (stars_.lvlT - stars_.lvl);
    if (std::fabs(stars_.lvlT - stars_.lvl) < 1.0e-7f) stars_.lvl = stars_.lvlT;
    stars_.a0 = stars_.a1; stars_.a1 = stars_.lvl;
    // Ringing stars follow the drone's common pitch movement (wow, bend, pitch mod, Doppler).
    bool any = false;
    float mul = 0.0f;
    for (auto& v : stars_.voices)
    {
        if (!v.on) continue;
        if (!any)
        {
            float c = vox_.synth().wow() + vox_.bend() + mod_.frame().cents;
            if (bh_.cents != 0.0f) c += bh_.cents;   // 1.53 redshift
            if (vox_.prog().lay() != 0.0f) c += vox_.prog().lay();   // 1.56 Parallel chord progression (glides with the drone)
            mul = std::exp2(c / 1200.0f) / sr_; any = true;
        }
        v.inc = clamp(v.hz * mul, 0.0f, 0.12f);   // modulator runs at 3x: stays below Nyquist
    }
    stars_.active = any;
}

// Step k: fire with probability Star Density; note, velocity and pan from (seed, k).
inline void Nebula::starTrigger(int64_t k, float lvl, bool euc)
{
    float u[5];
    Stars::step(Stars::seed(mod_.frame().evo.varSeed), k, u);
    if (!euc && u[0] >= stars_.dens) return;
    // Stars shine only while the drone has a note on; they take its pitch classes.
    uint16_t mask = 0;
    bool drone = false;
    for (const auto& v : vox_)
        if (v.env.isActive() && (v.gate || v.held) && v.note >= 0)
        {
            drone = true;
            mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));   // 1.42: moved pitch classes when Diatonic
            for (const auto& sl : v.slots)
                if (sl.gT > 0.0f) mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note + sl.off)));
        }
    if (!drone) return;
    if (!stars_.chord && music_.scaleMask != 0)
    {
        mask = 0;
        for (int p = 0; p < 12; ++p)
            if (Harmony::inScale(music_.scaleMask, music_.root, p)) mask |= (uint16_t)(1u << p);
    }
    const int base = 60 + music_.root + 12 * stars_.oct;
    int cand[Stars::kMaxCand], nc = 0;
    for (int n = base; n <= base + 12 * stars_.range && nc < Stars::kMaxCand; ++n)
        if (n >= 12 && n <= 120 && ((mask >> Harmony::pc(n)) & 1u)) cand[nc++] = n;
    if (nc == 0) return;
    const int note = cand[std::min(nc - 1, (int)(0.5f * (u[1] + u[2]) * (float)nc))];   // favours the middle
    const float cents = music_.tuning != 0 ? music_.centerCents + Harmony::justDev(note - music_.centerPc) : 0.0f;

    // Four notes at most: a fifth steals the quietest (25 ms fade-out), never cuts it.
    int live = 0, quiet = -1;
    float qa = 1.0e9f;
    for (int i = 0; i < Stars::kPool; ++i)
    {
        const Stars::Voice& v = stars_.voices[i];
        if (!v.on || v.dying) continue;
        ++live;
        const float a = v.amp + (v.atkLeft > 0 ? 1.0f : 0.0f);
        if (a < qa) { qa = a; quiet = i; }
    }
    if (live >= Stars::kLive && quiet >= 0)
    {
        Stars::Voice& q = stars_.voices[quiet];
        q.dying = true;
        q.dec = stars_.kill;
        if (q.atkLeft > 0) q.atkLeft = 0;
    }
    int slot = -1;
    for (int i = 0; i < Stars::kPool; ++i) if (!stars_.voices[i].on) { slot = i; break; }
    if (slot < 0) return;

    Stars::Voice& v = stars_.voices[slot];
    v = Stars::Voice();
    v.on = true;
    v.hz = 440.0f * std::exp2(((float)(note - 69) * 100.0f + cents) / 1200.0f);
    float vel = 0.55f + 0.45f * u[3];
    if (lvl != 1.0f) vel *= lvl;   // 1.61 Human
    const float pan = (2.0f * u[4] - 1.0f) * stars_.width;
    v.gL = vel * std::sqrt(0.5f * (1.0f - pan));
    v.gR = vel * std::sqrt(0.5f * (1.0f + pan));
    const float atkMs = 30.0f - 25.0f * stars_.tone;             // soft (30 ms) .. struck (5 ms)
    v.atkLeft = std::max(1, (int)(atkMs * 0.001f * sr_));
    v.atkStep = 1.0f / (float)v.atkLeft;
    v.dec = std::exp(-6.9078f / (stars_.len * sr_));             // -60 dB after Star Length
    v.idx = (0.03f + 0.45f * stars_.tone) * (0.6f + 0.4f * vel); // brightness (cycles of PM)
    v.idxDec = std::exp(-2.3026f / (std::max(0.05f, 0.3f * stars_.len) * sr_));   // -20 dB at 30 %
}

// Stars into the synth bus (before the movement stage and the FX). The level ramps by
// absolute position in the chunk, so a split chunk renders the same samples.
inline void Nebula::renderStars(float* outL, float* outR, int from, int n, int phase)
{
    const float d = (stars_.a1 - stars_.a0) / (float)kChunk;
    bool any = false;
    for (auto& v : stars_.voices)
    {
        if (!v.on) continue;
        // 1.20.1 (Phase 29, CPU; same output bit for bit): the star in a local copy (registers:
        // the output stores cannot alias it); same ticks, same expressions, same early stop.
        Stars::Voice sv = v;
        const float a0 = stars_.a0;
        for (int i = 0; i < n; ++i)
        {
            const float s = Stars::tick(sv) * (a0 + d * (float)(phase + 1 + i));
            outL[from + i] += s * sv.gL;
            if (outR != outL) outR[from + i] += s * sv.gR;
            if (!sv.on) break;
        }
        v = sv;
        any = any || v.on;
    }
    stars_.active = any;
}

// ---- 1.22 Water (stage in NebulaWater.h) ----------------------------------------------
// The key of this tick for the Water stage: Root, Scale, Tuning and the pitch classes the
// drone is sounding (like starTrigger()), then the stage's own tick (events, levels).
inline void Nebula::waterTick()
{
    Water::Key key;
    key.root = music_.root; key.scale = music_.scaleMask; key.tuning = music_.tuning;
    key.centerPc = music_.centerPc; key.centerCents = music_.centerCents;
    key.shift = bh_.cents;   // 1.53: new tuned water events take the redshift
    if (vox_.prog().layT() != 0.0f) key.shift += vox_.prog().layT();   // 1.56: and the chord they land in (Parallel)
    for (const auto& v : vox_)
        if (v.env.isActive() && (v.gate || v.held) && v.note >= 0)
        {
            key.drone = true;
            key.chord |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));   // 1.42: moved when Diatonic
            for (const auto& sl : v.slots)
                if (sl.gT > 0.0f) key.chord |= (uint16_t)(1u << Harmony::pc(progPc(v.note + sl.off)));
        }
    // 1.36: the water clock. Free: k = clock / 32 + water_.off (0 until a RECALL / project load:
    // the 1.35 clock). Water Sync on with the transport playing: k and the grid follow the song
    // position (the same bar plays the same water). CAPTURE stores k, RECALL rewinds the water to
    // it (the events after it repeat; what was ringing keeps ringing).
    const int64_t base = (int64_t)(clock_ / (uint64_t)kChunk);
    if (water_.loadPending) { water_.off = water_.loadK - base; water_.loadPending = false; }
    int64_t k = base + water_.off;
    if (mod_.capturing()) water_.cap = k;
    if (mod_.recalling()) { water_.off = water_.cap - base; k = water_.cap; }
    layers_.water().syncDiv = water_.sync;
    if (water_.sync != 0)
    {
        if (starSong_ && ppqPerSample_ > 0.0)
        {
            const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
            k = (int64_t)std::floor(ppq * 4096.0);   // > 1 tick apart up to 5000 BPM: unique per tick
            layers_.water().gridPos = ppq / water_.divBeats + 1.0e-7;
            layers_.water().gridStep = (double)kChunk * ppqPerSample_ / water_.divBeats;
        }
        else
        {
            layers_.water().gridStep = (double)kChunk * water_.bpm / (60.0 * (double)sr_ * water_.divBeats);
            layers_.water().gridPos = (double)k * layers_.water().gridStep + 1.0e-7;
        }
        layers_.water().stepSec = (float)(water_.divBeats * 60.0 / water_.bpm);
        layers_.water().barSec = (float)(beatsPerBar_ * 60.0 / water_.bpm);
    }
    // 1.61 Euc Drops: the tuned events only on the hits of the Euclidean pattern (rhythmTick()).
    layers_.water().euc = rhythm_.eucDrops != 0;
    if (layers_.water().euc)
    {
        layers_.water().eucHit = rhythm_.fire && Rhythm::euclid(rhythm_.k, rhythm_.eucDrops, rhythm_.grid.steps, rhythm_.eucRot);
        layers_.water().eucK = rhythm_.k;
        const double qps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
        layers_.water().eucSec = (float)((double)rhythm_.beats / (qps * (double)sr_));
        layers_.water().eucBoost = (float)rhythm_.grid.steps / (float)std::min(rhythm_.eucDrops, rhythm_.grid.steps);
        if (layers_.water().notes == 0) layers_.water().notes = 1;   // always in key (Free reads Scale; readParams() restores it)
    }
    water_.k = k;
    layers_.water().tick(Stars::seed(mod_.frame().evo.varSeed) ^ 0x57415452u, k, key);
}

// ---- 1.61 rhythm grid (NebulaRhythm.h) -------------------------------------------------
// Once per chunk, first in controlTick(), only while an Euclid layer or the Steps source runs: the swung
// step under this chunk (song position while the MPC plays, else the free grid from the block start).
// A new step fires once its Human delay has passed (up to 30 ms, at most a quarter of a step), unless
// Step Chance skips it; the Euclid layers then test their own pattern. The Steps source moves to the
// step's level, gliding over Seq Glide of a step.
inline void Nebula::rhythmTick()
{
    rhythm_.fire = false;
    if (!rhythm_.tickOn) return;
    const double qps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
    const double q = rhythm_.q0 + (double)(clock_ - blockClock_) * qps;
    int64_t k; float ph;
    Rhythm::swung(q / (double)rhythm_.beats + 1.0e-7, rhythm_.grid.swingO, k, ph);
    rhythm_.k = k;
    const float stepSec = (float)((double)rhythm_.beats / (qps * (double)sr_));
    if (k != rhythm_.firedK)
    {
        const float d = rhythm_.grid.human > 0.0f
                      ? rhythm_.grid.human * std::min(0.25f, 0.03f / std::max(stepSec, 1.0e-3f)) * Rhythm::rnd(rhythm_.grid.seed, 2, k) : 0.0f;
        if (ph >= d)
        {
            rhythm_.firedK = k;
            if (!(rhythm_.grid.chance < 1.0f && Rhythm::rnd(rhythm_.grid.seed, 0, k) >= rhythm_.grid.chance))
            {
                rhythm_.fire = true;
                rhythm_.fireLvl = rhythm_.grid.human > 0.0f ? 1.0f - 0.35f * rhythm_.grid.human * Rhythm::rnd(rhythm_.grid.seed, 1, k) : 1.0f;
            }
        }
    }
    if (rhythm_.seqOn)
    {
        if (k != rhythm_.seqK) { rhythm_.seqK = k; rhythm_.seqT = rhythm_.grid.lvl[Rhythm::patStep(k, rhythm_.grid.steps)]; }
        const float g = rhythm_.seqGlide * stepSec / 3.0f;   // ~95 % of the way in Seq Glide of a step
        const float c = g > 1.0e-4f ? 1.0f - std::exp(-(float)kChunk / (sr_ * g)) : 1.0f;
        rhythm_.seqVal += c * (rhythm_.seqT - rhythm_.seqVal);
        if (std::fabs(rhythm_.seqT - rhythm_.seqVal) < 1.0e-6f) rhythm_.seqVal = rhythm_.seqT;
    }
}

// ---- 1.62 Cosmos (NebulaCosmos.h) ------------------------------------------------------
// Once per chunk after waterTick(), only while COSMOS is on or the stage still sounds. The key: the scale's
// pitch classes (or, with Scale Free, the sounding notes' ones), tuned like the drone (Just / Cosmic: the
// same cents as the voices); its table of note frequencies is rebuilt only when it changes. New events take
// the Black Hole's redshift and a Parallel progression (like the water's tuned events). Euc Pulsar: the
// clicks on the hits of the rhythm grid's Euclidean pattern (rhythmTick()).
// 1.64: the key table is keyTable() (shared with Endless and Satellite; keyDrone_ = a note sounds).
inline bool Nebula::keyTable()
{
    uint16_t mask = 0;
    bool drone = false;
    for (const auto& v : vox_)
        if (v.env.isActive() && v.note >= 0)
        {
            if (v.gate || v.held) drone = true;
            if (music_.scaleMask == 0) mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));
        }
    if (music_.scaleMask != 0)
    {
        mask = 0;
        for (int p = 0; p < 12; ++p)
            if (Harmony::inScale(music_.scaleMask, music_.root, p)) mask |= (uint16_t)(1u << p);
    }
    if (mask == 0) mask = (uint16_t)(1u << music_.root);
    uint32_t cb;
    std::memcpy(&cb, &music_.centerCents, 4);
    const uint64_t sig = (uint64_t)mask | ((uint64_t)(music_.root & 15) << 12) | ((uint64_t)(music_.tuning & 15) << 16)
                       | ((uint64_t)(music_.centerPc & 15) << 20) | ((uint64_t)cb << 32);
    keyDrone_ = drone;
    if (sig != cosSig_)
    {
        cosSig_ = sig;
        ++cosGen_;
        for (int n = 0; n < 128; ++n)
        {
            if (!((mask >> Harmony::pc(n)) & 1u)) { cosHz_[n] = 0.0f; continue; }
            const float cents = music_.tuning != 0 ? music_.centerCents + Harmony::justDev(n - music_.centerPc) : 0.0f;
            cosHz_[n] = 440.0f * std::exp2(((float)(n - 69) * 100.0f + cents) / 1200.0f);
        }
        return true;
    }
    return false;
}

inline void Nebula::cosTick()
{
    keyTable();
    const bool drone = keyDrone_;
    float shift = bh_.cents;
    if (vox_.prog().layT() != 0.0f) shift += vox_.prog().layT();
    const float mul = shift != 0.0f ? std::exp2(shift / 1200.0f) : 1.0f;
    const bool euc = rhythm_.eucPulsar != 0;
    const bool hit = euc && rhythm_.fire && Rhythm::euclid(rhythm_.k, rhythm_.eucPulsar, rhythm_.grid.steps, rhythm_.eucRot);
    layers_.cosmos().tick(Stars::seed(mod_.frame().evo.varSeed) ^ 0x434F534Du, (int64_t)(clock_ / (uint64_t)kChunk), drone, cosHz_, cosGen_,
              mul, euc, hit, rhythm_.fireLvl);   // "COSM"
}

// ---- 1.64 Endless + Satellite (NebulaSky.h) -----------------------------------------------
// Once per chunk after cosTick(), only while Endless or Satellite is above 0 or still sounds. The key table
// is the one Cosmos uses (keyTable(): the scale's notes, or with Scale Free the sounding notes', tuned like
// the drone); the pitch factor is the Black Hole's redshift and a Parallel progression, like Cosmos.
inline void Nebula::skyTick()
{
    keyTable();
    float shift = bh_.cents;
    if (vox_.prog().layT() != 0.0f) shift += vox_.prog().layT();
    const float mul = shift != 0.0f ? std::exp2(shift / 1200.0f) : 1.0f;
    layers_.sky().tick(Stars::seed(mod_.frame().evo.varSeed) ^ 0x534B5900u, (int64_t)(clock_ / (uint64_t)kChunk), keyDrone_, cosHz_, cosGen_,
              music_.root, mul);   // "SKY"
}

// ---- 1.67 City (NebulaCity.h) ---------------------------------------------------------------
// Once per chunk after skyTick(), only while CITY is on or the stage still sounds. The key table is the one Cosmos
// uses (keyTable()); the hum sits on Root; the pitch factor is the Black Hole's redshift and a Parallel
// progression, like Cosmos.
inline void Nebula::cityTick()
{
    keyTable();
    float shift = bh_.cents;
    if (vox_.prog().layT() != 0.0f) shift += vox_.prog().layT();
    const float mul = shift != 0.0f ? std::exp2(shift / 1200.0f) : 1.0f;
    layers_.city().tick(Stars::seed(mod_.frame().evo.varSeed) ^ 0x43495459u, (int64_t)(clock_ / (uint64_t)kChunk), keyDrone_, cosHz_, cosGen_,
               music_.root, mul);   // "CITY"
}

// ---- harmony (tables in NebulaHarmony.h) -------------------------------------------
// Harmony step on the 128-sample grid: the step's random numbers come from the evolution
// clock (seeded like the lanes), then every sounding voice updates its chord-tone slots.
inline void Nebula::harmonyTick()
{
    const double tt = mod_.frame().evo.t / kHarmSeg;
    const int64_t j = (int64_t)std::floor(tt);
    auto u = [&](int lane) { return clamp(0.5f * (mod_.seedRnd(lane, j) + 1.0f), 0.0f, 0.9999f); };
    hU_[0] = u(8); hU_[1] = u(9); hU_[2] = u(10);
    for (auto& v : vox_) if (v.env.isActive()) assignTones(v, false);
}

// 1.10 Colour: the sounding pitch classes (strongest first) and the vowel motion, on the
// 128-sample grid. Pitch = note + oscillator offset + tuning (Just / Cosmic) + chord-tone
// offsets + pitch bend / mod-matrix pitch; weights = envelope x velocity x level.
// 1.19 (Phase 26): the Grain / Strings destinations of the mod matrix and Express (slewed,
// like every destination) for the FX tick at clock_. Read by the stages when they latch.
inline void Nebula::stageModSnapshot()
{
    const uint32_t i = (uint32_t)(clock_ / kFxTick) & (uint32_t)(kRing - 1);
    GrainCloud::Mod& g = grainRing_[i];
    g.mix = mod_.frame().cur[Move::kGrainMix]; g.size = mod_.frame().cur[Move::kGrainSize];
    g.dens = mod_.frame().cur[Move::kGrainDens]; g.spray = mod_.frame().cur[Move::kGrainSpray];
    SympStrings::Mod& s = strRing_[i];
    s.mix = mod_.frame().cur[Move::kStrMix]; s.decay = mod_.frame().cur[Move::kStrDecay]; s.bright = mod_.frame().cur[Move::kStrBright];
    s.prog = vox_.prog().lay();   // 1.56: the Parallel chord progression, per tick (block-size independent)
}

inline void Nebula::colourSnapshot(Colour::Tick& t)
{
    t.vowelMod = vowelMove_ * 2.0f * mod_.frame().lane[4];
    t.fmMod = t.rsMod = 0.0f;
    if (extMod_)   // 1.36 routes (the frame, latched with the rest of the tick)
    {
        if (mod_.frame().cur[Move::kVowel] != 0.0f) t.vowelMod += 2.0f * mod_.frame().cur[Move::kVowel];
        t.fmMod = 0.6f * mod_.frame().cur[Move::kFmtMix];
        t.rsMod = 0.6f * mod_.frame().cur[Move::kResoMix];
    }
    float pc[24], w[24]; int m = 0;
    auto add = [&](float cents, float wt)
    {
        if (wt <= 1.0e-4f) return;
        const float p = cents - 1200.0f * std::floor(cents / 1200.0f);
        for (int i = 0; i < m; ++i)
        {
            float d = std::fabs(p - pc[i]); d = std::min(d, 1200.0f - d);
            if (d < 15.0f) { w[i] += wt; return; }
        }
        if (m < 24) { pc[m] = p; w[m] = wt; ++m; }
    };
    float common = vox_.bend() + mod_.frame().cents + vox_.prog().cents();   // 1.39: + the chord progression
    if (bh_.cents != 0.0f) common += bh_.cents;            // 1.53: + the Black Hole redshift
    for (const auto& v : vox_)
    {
        if (!v.env.isActive() || v.note < 0) continue;
        const float vw = v.env.level() * v.vel;
        float b = 100.0f * (float)v.note + v.tuneT + v.diaT + common;   // 1.42: + Diatonic
        if (v.gl != 0.0f) b += v.gl;   // 1.74 BED
        add(b + cents1Base_, vw * (0.25f + lvl1_));
        add(b + cents2Base_, vw * lvl2_);
        for (const auto& s : v.slots)
            if (s.gT > 0.0f) add(b + cents1Base_ + s.cT + s.diaT, vw * s.gT * vc_.chordLvlT);
    }
    // Strongest first (stable: equal weights keep their order).
    int idx[24];
    for (int i = 0; i < m; ++i) idx[i] = i;
    for (int i = 1; i < m; ++i)
        for (int j = i; j > 0 && w[idx[j - 1]] < w[idx[j]]; --j) std::swap(idx[j - 1], idx[j]);
    t.n = std::min(m, Colour::kCombs);
    for (int i = 0; i < t.n; ++i) t.pc[i] = pc[idx[i]];
}

// Target tone set of a voice -> slots: common tones stay, new ones fade in, others fade out.
inline void Nebula::assignTones(Voice& v, bool snapNow)
{
    int t[Harmony::kMaxTones + 1];
    // 1.74: in the BED only the triad's first voice carries the program's Drone Voices.
    const bool own = !isBed_ || v.role == 1;
    const int n = Harmony::tones(v.note, own ? chordIdx_ : 0, voicing_, chordOct_, music_.scaleMask, music_.root,
                                 own ? harmDrift_ : 0.0f, stab_, hU_[0], hU_[1], hU_[2], t);
    const float gain = n > 0 ? 1.0f / std::sqrt((float)n) : 0.0f;
    const bool just = music_.tuning != 0;
    v.tuneT = just ? music_.centerCents + Harmony::justDev(v.note - music_.centerPc) : 0.0f;
    bool keep[kSlots] = {};
    bool placed[Harmony::kMaxTones + 1] = {};
    bool fresh[kSlots] = {};   // 1.42: slots that take a new tone now
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < kSlots; ++k)
        {
            Slot& s = v.slots[k];
            if (keep[k] || s.gT <= 0.0f || s.off != t[i]) continue;
            keep[k] = true; placed[i] = true;
            s.gT = gain;
            s.cT = 100.0f * (float)t[i] + (just ? Harmony::justDev(t[i]) : 0.0f);
            break;
        }
    for (int k = 0; k < kSlots; ++k) if (!keep[k]) v.slots[k].gT = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        if (placed[i]) continue;
        // Only a silent slot is taken (never cut a fading tone); otherwise the tone waits
        // for the next harmony tick.
        int best = -1;
        for (int k = 0; k < kSlots; ++k)
            if (!keep[k] && v.slots[k].g <= 0.0f) { best = k; break; }
        if (best < 0) break;
        Slot& s = v.slots[best];
        keep[best] = true; fresh[best] = true;
        s.off = t[i];
        s.cT = s.c = 100.0f * (float)t[i] + (just ? Harmony::justDev(t[i]) : 0.0f);
        s.gT = gain;
        s.dia = s.diaT = 0.0f;   // 1.42: set by ChordProgression::targets() below (a new tone starts at its target)
        s.g = snapNow ? gain : 0.0f;
        s.a0 = s.a1 = s.g * vox_.synth().chordLvl() * 0.5f;
        const uint32_t h = EvoLanes::mix32((uint32_t)(v.note * 131 + t[i] + 64) ^ (vox_.order() * 0x9E3779B9u));
        s.oL.setPhase((float)(h >> 8) * (1.0f / 16777216.0f));
        s.oR.setPhase((float)(EvoLanes::mix32(h) >> 8) * (1.0f / 16777216.0f));
    }
    if (snapNow) v.tune = v.tuneT;
    // 1.42 Diatonic: per-note / per-tone targets (only touched while Diatonic runs or is gliding back).
    bool dia = vox_.prog().dia() || v.diaT != 0.0f || v.dia != 0.0f;
    for (int k = 0; k < kSlots && !dia; ++k) dia = v.slots[k].diaT != 0.0f || v.slots[k].dia != 0.0f;
    if (dia)
    {
        vox_.prog().targets(v, snapNow, music_);
        for (int k = 0; k < kSlots; ++k)
            if (snapNow || fresh[k]) v.slots[k].dia = v.slots[k].diaT;   // a new tone starts at its target
    }
}

inline void Nebula::snapControls()
{
    vox_.synth().snap(vc_);
}

// ---- the CAPTURE hash (audio thread) ----------------------------------------------------------------------------
// Hash of everything that shapes the sound (the parameters except the performance controls, plus the held notes):
// an equal hash at recall time = fully reproducible. It hashes the host's parameter set itself (like the state), so it
// reads the parameters directly. Captures in old projects stay Exact: a parameter added later counts only away from
// its default, and lists that grew hash their old normalisation.
inline uint32_t Nebula::soundHash() const
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < kNumParams; ++i)
    {
        if (isLive(i)) continue;   // live performance controls: never the sound (the rhythm after them is)
        if (i == kHold || i == kReleaseBtn || i == kHoldMode || i == kEvoFreeze
            || i == kCapture || i == kRecall || i == kReEvolve
            || i == kFlyBtn || i == kFlySrc || i == kFlyNote) continue;
        if (i == kLoopOn || i == kLoopRec) continue;   // performance (the take is not captured)
        if (i == kCpuGuard) continue;                  // a CPU setting, not the sound
        if (i == kCollapse) continue;                  // a performance button (its state is not captured)
        // Express routes act only on live pressure / wheel (never captured): performance.
        if (i >= kPrsDst1 && i <= kPrsCurve) continue;
        // Mutate controls do not shape the sound (their results are ordinary parameters).
        if (i >= kMutate && i < kLfo1Sync) continue;
        if (i == kMutBack || i == kMutFwd) continue;   // MUTATE history buttons
        if (i >= kLockOsc && i <= kLockMod) continue;  // MUTATE locks (settings, not sound)
        // Tempo sync: a Div counts only while its Sync is on (the rule below skips defaults).
        if (i > kLfo1Sync && i <= kOrbDiv && ((i - kLfo1Sync) & 1) && !getBool(i - 1)) continue;
        // Morph: the target counts only while Morph is above 0 (Morph itself: rule below).
        if (i == kMorphTgt && get(kMorph) == 0.0f) continue;
        // Rev Mode / Shim Interval: count only when not at default (old captures stay Exact).
        if (i >= kRevMode && get(i) == param(i).def) continue;
        // The harmony, colour and later parameters count only when used, so captures made before them stay Exact.
        if (i >= kDroneVox && i < kLfo1Shape && get(i) == param(i).def) continue;
        // From the LFO shapes on: "at default" with a tolerance, because a log parameter reset to its default (old
        // projects) does not round-trip bit-exactly through normalised.
        if (i >= kLfo1Shape && std::fabs(get(i) - param(i).def) <= 1.0e-4f * std::max(1.0f, std::fabs(param(i).def))) continue;
        float v = getNormalised(i);
        // The slot destination list grew (11 -> 18 choices and more), which moved every destination's normalised
        // value; hash the 11-choice normalisation (index / 10) so captures stay Exact.
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 1)
            v = (float)getInt(i) / (float)(Move::kLegacyDest - 1);
        // The macro destinations hash their 26-choice normalisation (index / 25), from before Horizon.
        if (i >= kMac1DstA && i <= kMacLast && ((i - kMac1DstA) & 1) == 0)
            v = (float)getInt(i) / (float)(Move::kDest152 - 1);
        // Rev Mode grew (Classic / Lush + Vast): hash the two-choice normalisation (index / 1).
        if (i == kRevMode) v = (float)getInt(i);
        // The source lists grew (8 -> 12 and more): hash the 8-choice normalisation (index / 7).
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 0)
            v = (float)getInt(i) / (float)(Move::kLegacySources - 1);
        uint32_t b; std::memcpy(&b, &v, 4);
        h = (h ^ b) * 16777619u;
    }
    int notes[kMaxHeld], c = 0;
    for (const auto& v : vox_)
        if (v.held && v.env.isActive() && c < kMaxHeld) notes[c++] = v.note;
    for (int i = 1; i < c; ++i)
        for (int j = i; j > 0 && notes[j - 1] > notes[j]; --j) std::swap(notes[j - 1], notes[j]);
    for (int i = 0; i < c; ++i) h = (h ^ (uint32_t)(notes[i] + 1)) * 16777619u;
    return h;
}

// soundHash() is a pure function of the normalised parameter values and the held notes, but costs ~180 plain-value
// conversions (pow for log parameters) per block: the last hash is reused while none of its inputs changed (same
// bits). Audio thread only (handleEvoControls()).
inline uint32_t Nebula::soundHashCached()
{
    bool same = hashValid_;
    for (int i = 0; i < kNumParams; ++i)
    {
        const float v = getNormalised(i);
        uint32_t b; std::memcpy(&b, &v, 4);
        if (b != hashNorm_[i]) { hashNorm_[i] = b; same = false; }
    }
    int notes[kMaxHeld], c = 0;
    for (const auto& v : vox_)
        if (v.held && v.env.isActive() && c < kMaxHeld) notes[c++] = v.note;
    if (c != hashNoteN_) { hashNoteN_ = c; same = false; }
    for (int i = 0; i < c; ++i) if (notes[i] != hashNotes_[i]) { hashNotes_[i] = notes[i]; same = false; }
    if (!same) { hashVal_ = soundHash(); hashValid_ = true; }
    return hashVal_;
}
