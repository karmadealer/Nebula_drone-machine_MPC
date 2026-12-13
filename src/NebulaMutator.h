// Nebula - Mutator: MUTATE (one press = a musical variation of the sound), its history (MUT BACK / MUT FWD) and
// the press guard.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// One press moves a musical subset of the sound towards a random point inside "safe" ranges. Mutate Amt = how far:
// each continuous parameter goes Amt of the way (in normalised units) from its current value to a random target in
// its safe range; a discrete one (wave, octave, chord, mod routing) changes with probability ~Amt to a value from
// its safe set. Amt 0 = no change. Kept: Master, HOLD / Hold Mode / Fade, Attack / Release times, Unison / Voices /
// Quality (CPU), evolution, moods, movement switches, stars, Express routes, Rev Mode, Osc1 pitch and, unless
// Mutate Harm is on, Root / Scale / Tuning / Voicing / Chord Oct (and only open chords). Lock Osc / Filter / FX /
// Mod keep a whole family. A module's parameters (Texture, Cross FM, subharmonics, filter 2, Water, City, Mono
// Bass, shimmer extensions, Pulse, Strum, 1.80: Cosmos) move only while it is in use: MUTATE never switches a module on or off.
// Mut Dir leans the press one way (leanTo()).
//
// Deterministic: every random number is a hash of (press counter, parameter, salt); the counter is saved in the
// project (extra state v12), so after a reload the same presses give the same parameters. Jumps glide like a
// program change (30 ms control glide, evolution glide offset, chord slot crossfades), so nothing clicks.
//
// The history keeps the normalised values of every parameter before / after each of the last kHist presses that
// changed something (oldest first). pos_ = steps that can be undone; steps pos_ .. steps_ can be redone. It
// belongs to the thread holding the press guard (enter() / lock() ... leave()).
//
// The Mutator reads and writes the parameters live, through a port, not through the block's ParamSnapshot: a press
// runs on the thread that pressed (the UI thread, or the audio thread at a quantized bar line) and rereads values
// it has just written. The port (Nebula::MutPort) gives
//   float plain(i), int whole(i), bool on(i), float norm(i), void setPlain(i, v), void setNorm(i, v),
//   const mpc::Param& info(i).
// Includes no engine (NebulaParamIds comes first, from NebulaParams.h).
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>
#include "dsp/math.h"
#include "NebulaMove.h"
#include "NebulaStateCodec.h"

class Mutator : private NebulaParamIds
{
    using Move = nebula::Move;

public:
    static constexpr int kHist = 8;

    // The hash every MUTATE random number comes from (also the voices' Random strum order, the chord walk).
    static uint32_t hash(uint32_t x);

    // A press (inside the guard): the next counter value, the history step if it changed something.
    template <class Port> void press(Port& p);
    // MUT BACK / MUT FWD (inside the guard): undo / redo one step, if there is one.
    template <class Port> void back(Port& p) { if (pos_ > 0) apply(p, --pos_, false); publish(); }
    template <class Port> void forward(Port& p) { if (pos_ < steps_) apply(p, pos_++, true); publish(); }

    // The press guard. enter(): false = a press is in progress (skip). lock(): wait for it (program changes, state
    // loads and saves; never the audio thread); false = gave up. leave() after either.
    bool enter() { return !busy_.exchange(true, std::memory_order_acquire); }
    bool lock();
    void leave() { busy_.store(false, std::memory_order_release); }
    void clear();   // a new history (a program change), inside the guard

    // The MUT BACK / FWD value texts: the audio thread latches the published pair once per block, so a host that
    // probes the texts without running audio (the SDK's parameter dump) sees plain Off / On.
    void latchTexts()
    {
        posShown_.store(posPend_.load(std::memory_order_relaxed), std::memory_order_relaxed);
        stepsShown_.store(stepsPend_.load(std::memory_order_relaxed), std::memory_order_relaxed);
    }
    int shownPos() const { return posShown_.load(std::memory_order_relaxed); }
    int shownSteps() const { return stepsShown_.load(std::memory_order_relaxed); }

    // The press counter (extra state v12). Set only on the thread that presses, or by a state load.
    uint32_t count() const { return count_.load(std::memory_order_relaxed); }
    void setCount(uint32_t n) { count_.store(n, std::memory_order_relaxed); }

    // ---- extra state v20: u8 1, u8 steps, u8 position, steps x {u16 n, n x {u16 parameter, f32 before,
    // f32 after}} (oldest step first, normalised values of the parameters it changed). The caller holds lock().
    void save(StateWriter& w) const;
    // A history read from a project, adopted at the end of the load.
    struct Step { int n; uint16_t idx[kNumParams]; float b[kNumParams], a[kNumParams]; };
    struct Loaded { std::vector<Step> steps; int pos = 0; };
    // Reads the steps from data[q] (after the u8 1, steps, position bytes at data[at]): whole or not at all (false:
    // a damaged block, in.steps empty). q ends after the last step read. fromSchema(i, f): a stored value as today's.
    template <class FromSchema>
    static bool read(const uint8_t* data, size_t size, size_t at, size_t& q, FromSchema&& fromSchema, Loaded& in);
    // Inside the guard: the loaded steps over the current values (a step's untouched parameters hold the loaded
    // values on both sides, never written by it).
    template <class Port> void adopt(const Loaded& in, Port& p);

private:
    static float rnd(uint32_t press, int what, int salt);
    template <class Port> void mutF(Port& p, uint32_t n, float a, int i, float lo, float hi);
    template <class Port> void mutC(Port& p, uint32_t n, float a, float prob, int i, std::initializer_list<int> set_);
    static float shapeGain(float p);
    template <class Port> void leanTo(Port& p, uint32_t n, float full, int dir, const float* prev);
    template <class Port> void apply(Port& p, int step, bool forward);
    void publish();

    std::atomic<uint32_t> count_{0};
    std::atomic<bool> busy_{false};
    struct MutStep { float before[kNumParams]; float after[kNumParams]; };
    MutStep hist_[kHist];
    int steps_ = 0, pos_ = 0;
    // publish() writes the pending pair (guard holder), latchTexts() copies it to the shown pair (audio thread).
    std::atomic<int> posPend_{0}, stepsPend_{0}, posShown_{0}, stepsShown_{0};
};

inline uint32_t Mutator::hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}

inline float Mutator::rnd(uint32_t press, int what, int salt)
{
    const uint32_t h = hash(press * 0x9E3779B9u ^ hash((uint32_t)what * 0x85EBCA6Bu + (uint32_t)salt * 0xC2B2AE35u + 0x6A09E667u));
    return (float)(h >> 8) * (1.0f / 16777216.0f);   // [0, 1)
}

// Continuous: Amt of the way to a random target in [lo, hi] (plain units, any mapping).
template <class Port>
inline void Mutator::mutF(Port& p, uint32_t n, float a, int i, float lo, float hi)
{
    const float nlo = p.info(i).toNormalised(lo), nhi = p.info(i).toNormalised(hi);
    const float target = nlo + rnd(n, i, 1) * (nhi - nlo);
    const float cur = p.norm(i);
    p.setNorm(i, cur + a * (target - cur));
}

// Discrete: with probability a * prob, one value of the safe set.
template <class Port>
inline void Mutator::mutC(Port& p, uint32_t n, float a, float prob, int i, std::initializer_list<int> set_)
{
    if (rnd(n, i, 2) >= a * prob) return;
    const int k = std::min((int)set_.size() - 1, (int)(rnd(n, i, 3) * (float)set_.size()));
    p.setPlain(i, (float)*(set_.begin() + k));
}

// Relative output peak of an oscillator shape position (wave + morph, 0..4; measured on Init
// through the filter: sine +0.8, triangle -0.8, saw 0, square +3.5 dB), as a gain.
inline float Mutator::shapeGain(float p)
{
    static const float t[9] = {0.8f, 0.1f, -0.8f, -0.6f, 0.0f, 2.3f, 3.5f, 2.1f, 0.8f};
    const float x = mpc::dsp::clamp(p, 0.0f, 4.0f) * 2.0f;
    const int i = std::min(7, (int)x);
    return mpc::dsp::dbToGain(t[i] + (x - (float)i) * (t[i + 1] - t[i]));
}

template <class Port>
inline void Mutator::press(Port& p)
{
    // The values before this press; the step is stored below if the press changed any.
    float before[kNumParams];
    for (int i = 0; i < kNumParams; ++i) before[i] = p.norm(i);
    const uint32_t n = count_.load(std::memory_order_relaxed) + 1;
    count_.store(n, std::memory_order_relaxed);
    const float full = mpc::dsp::clamp(p.plain(kMutAmt) * 0.01f, 0.0f, 1.0f);
    // Mut Dir: with a direction the random part goes half as far and the direction's own parameters
    // then lean that way (see the end of this block). Random (0) = the plain random press.
    const int dir = mpc::dsp::clamp(p.whole(kMutDir), 0, 5);
    const float a = dir != 0 ? 0.5f * full : full;
    float prev[kNumParams];
    if (dir != 0) for (int i = 0; i < kNumParams; ++i) prev[i] = p.plain(i);
    const bool harm = p.on(kMutHarm);
    // Locks: a family that is locked is skipped (the others get the same values as unlocked).
    const bool lkOsc = p.on(kLockOsc), lkFlt = p.on(kLockFlt), lkFx = p.on(kLockFx), lkMod = p.on(kLockMod);
    if (a > 0.0f)
    {
      if (!lkOsc)
      {
        // Oscillators (Osc1 pitch kept: the drone stays in its register). The level is mutated
        // as an "effective" level (level x shape gain), so a new wave keeps the loudness in range.
        const float e1 = p.plain(kOsc1Level) * shapeGain((float)p.whole(kOsc1Wave) + p.plain(kOsc1Morph) * 0.01f);
        const float e2 = p.plain(kOsc2Level) * shapeGain((float)p.whole(kOsc2Wave) + p.plain(kOsc2Morph) * 0.01f);
        mutC(p, n, a, 0.5f, kOsc1Wave, {0, 1, 2, 3});
        mutC(p, n, a, 0.5f, kOsc2Wave, {0, 1, 2, 3});
        mutF(p, n, a, kOsc1Morph, 0.0f, 100.0f);
        mutF(p, n, a, kOsc2Morph, 0.0f, 100.0f);
        const float t1 = 50.0f + 20.0f * rnd(n, kOsc1Level, 1), t2 = 20.0f + 25.0f * rnd(n, kOsc2Level, 1);
        p.setPlain(kOsc1Level, mpc::dsp::clamp((e1 + a * (t1 - e1)) / shapeGain((float)p.whole(kOsc1Wave) + p.plain(kOsc1Morph) * 0.01f), 20.0f, 100.0f));
        p.setPlain(kOsc2Level, mpc::dsp::clamp((e2 + a * (t2 - e2)) / shapeGain((float)p.whole(kOsc2Wave) + p.plain(kOsc2Morph) * 0.01f), 0.0f, 100.0f));
        mutC(p, n, a, 0.5f, kOsc2Oct, {-1, 0, 1});
        mutC(p, n, a, 0.5f, kOsc2Semi, {0, 7, -5, 12});
        // Osc2 Fine: +-3..8 ct, never ~0 (an osc2 locked in phase with another note would give a
        // static, random peak level instead of a gentle beat).
        mutF(p, n, a, kOsc2Fine, rnd(n, kOsc2Fine, 4) < 0.5f ? -8.0f : 3.0f, rnd(n, kOsc2Fine, 4) < 0.5f ? -3.0f : 8.0f);
        mutF(p, n, a, kDetune, 4.0f, 20.0f);
        mutF(p, n, a, kSpread, 50.0f, 95.0f);
        mutF(p, n, a, kSubLevel, 0.0f, 25.0f);
        mutF(p, n, a, kNoiseLevel, 0.0f, 14.0f);
        mutF(p, n, a, kNoiseTone, 1000.0f, 6000.0f);
        // Drone Voices: open chords only, unless Mutate Harm (then any chord + the harmony).
        if (harm) mutC(p, n, a, 0.5f, kDroneVox, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
        else mutC(p, n, a, 0.5f, kDroneVox, {0, 1, 2, 3, 4, 5, 6});
        mutF(p, n, a, kChordLvl, 20.0f, 30.0f);
        // Texture (only while it plays: MUTATE never switches a module on or off).
        if (p.plain(kTexMix) > 0.0f)
        {
            mutF(p, n, a, kTexMix, 20.0f, 60.0f);
            mutF(p, n, a, kTexScan, 5.0f, 50.0f);
            mutF(p, n, a, kTexPos, 0.0f, 100.0f);
            mutF(p, n, a, kTexTone, 35.0f, 65.0f);
        }
        // Cross FM and the subharmonics (only while they play). Sub Div among /2 /3 /4 /6 /8.
        if (p.plain(kXfmAmt) > 0.0f)
        {
            mutF(p, n, a, kXfmAmt, 15.0f, 60.0f);
            mutF(p, n, a, kXfmTone, 30.0f, 80.0f);
            mutC(p, n, a, 0.3f, kXfmMode, {0, 1, 2});
        }
        if (p.plain(kSubh1Lvl) > 0.0f) { mutF(p, n, a, kSubh1Lvl, 25.0f, 70.0f); mutC(p, n, a, 0.3f, kSubh1Div, {0, 1, 2, 4, 6}); }
        if (p.plain(kSubh2Lvl) > 0.0f) { mutF(p, n, a, kSubh2Lvl, 25.0f, 70.0f); mutC(p, n, a, 0.3f, kSubh2Div, {0, 1, 2, 4, 6}); }
      }
      if (!lkFlt)
      {
        mutF(p, n, a, kAir, 20.0f, 60.0f);
        // Filter.
        mutF(p, n, a, kCutoff, 900.0f, 4500.0f);
        mutF(p, n, a, kReso, 0.0f, 30.0f);
        mutF(p, n, a, kLfoRate, 0.02f, 0.3f);
        mutF(p, n, a, kLfoDepth, 10.0f, 45.0f);
        // Colour.
        mutF(p, n, a, kVowel, 0.0f, 100.0f);
        mutF(p, n, a, kVowelMove, 0.0f, 60.0f);
        mutF(p, n, a, kFmtShift, -3.0f, 3.0f);
        mutF(p, n, a, kFmtMix, 0.0f, 35.0f);
        mutF(p, n, a, kResoMix, 0.0f, 20.0f);
        mutF(p, n, a, kResoDecay, 1.0f, 6.0f);
        mutF(p, n, a, kResoBright, 20.0f, 80.0f);
        // Multimode filter: Flt Mode among BP / HP / Notch only when it is one of them (LP and
        // Comb stay), filter 2 only while it is on, Flt FM only while it is above 0.
        {
            const int fm1 = p.whole(kFltMode);
            if (fm1 >= 1 && fm1 <= 3) mutC(p, n, a, 0.3f, kFltMode, {1, 2, 3});
        }
        if (p.whole(kFlt2Mode) != 0)
        {
            mutC(p, n, a, 0.3f, kFlt2Mode, {1, 2, 3, 4});
            mutF(p, n, a, kFlt2Oct, -2.0f, 2.0f);
            mutF(p, n, a, kFlt2Reso, 0.0f, 50.0f);
            mutC(p, n, a, 0.3f, kFltRoute, {0, 1});
        }
        if (p.plain(kFltFm) > 0.0f) mutF(p, n, a, kFltFm, 10.0f, 60.0f);
      }
      if (!lkFx)
      {
        // FX amounts (Rev Mode kept: CPU).
        mutF(p, n, a, kDrive, 5.0f, 25.0f);
        mutF(p, n, a, kEnsMix, 20.0f, 50.0f);
        mutF(p, n, a, kEnsDepth, 30.0f, 70.0f);
        mutF(p, n, a, kDlyFb, 25.0f, 50.0f);
        mutF(p, n, a, kDlyTone, 2000.0f, 6000.0f);
        mutF(p, n, a, kDlyMix, 10.0f, 22.0f);
        mutF(p, n, a, kRevSize, 60.0f, 85.0f);
        mutF(p, n, a, kRevDamp, 20.0f, 70.0f);
        mutF(p, n, a, kBloom, 35.0f, 65.0f);
        mutF(p, n, a, kShimmer, 5.0f, 30.0f);
        mutF(p, n, a, kRevMix, 40.0f, 50.0f);
        // Water and Mono Bass (only while they are on).
        if (p.on(kWaterOn))
        {
            mutF(p, n, a, kDropDens, 15.0f, 60.0f);
            mutF(p, n, a, kSceneAmt, 30.0f, 70.0f);
            mutF(p, n, a, kWaterDepth, 0.0f, 40.0f);
            mutF(p, n, a, kWaterWidth, 50.0f, 90.0f);
            mutC(p, n, a, 0.4f, kDropNotes, {1, 2});
        }
        // City (only while it is on; the scene and Event Mix are the player's choice: kept).
        if (p.on(kCityOn))
        {
            mutF(p, n, a, kCityTone, 30.0f, 70.0f);
            if (p.plain(kEvtRate) > 0.0f) mutF(p, n, a, kEvtRate, 10.0f, 60.0f);   // never switches the events on
            mutF(p, n, a, kCityDist, 20.0f, 80.0f);
            mutF(p, n, a, kCityWidth, 50.0f, 90.0f);
        }
        // 1.80 Cosmos (only while it is on; each voice of it only while it sounds: MUTATE never switches one on).
        // Kept: Cosmos Level (the mix), Pulsar Rate and Euc Pulsar (the rhythm), Whistle Fall's 0.5 s floor.
        if (p.on(kCosmosOn))
        {
            mutF(p, n, a, kCosKey, 40.0f, 100.0f);
            mutF(p, n, a, kCosWidth, 50.0f, 90.0f);
            mutF(p, n, a, kCosTone, 30.0f, 70.0f);
            if (p.plain(kWhistlers) > 0.0f) { mutF(p, n, a, kWhistlers, 15.0f, 60.0f); mutF(p, n, a, kWhisFall, 1.0f, 4.0f); }
            if (p.plain(kMagChorus) > 0.0f) { mutF(p, n, a, kMagChorus, 15.0f, 60.0f); mutF(p, n, a, kChorusRise, 20.0f, 80.0f); }
            if (p.plain(kPulsar) > 0.0f) { mutF(p, n, a, kPulsar, 20.0f, 60.0f); mutF(p, n, a, kPulsarTone, 20.0f, 80.0f); }
            if (p.plain(kCosHiss) > 0.0f) mutF(p, n, a, kCosHiss, 10.0f, 45.0f);
            if (p.plain(kCosStatic) > 0.0f) mutF(p, n, a, kCosStatic, 5.0f, 35.0f);
        }
        if (p.on(kMonoBass)) mutF(p, n, a, kMonoFreq, 80.0f, 200.0f);
        // Shimmer extensions, only while in use (Blend above 0, Mode not Normal: never switched on).
        if (p.plain(kShimBlend) > 0.0f) mutF(p, n, a, kShimBlend, 15.0f, 50.0f);
        if (p.whole(kShimMode) != 0) mutC(p, n, a, 0.3f, kShimMode, {1, 2, 3});
      }
        if (harm)
        {
            mutC(p, n, a, 0.5f, kRoot, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
            mutC(p, n, a, 0.5f, kScale, {0, 1, 2, 3, 4, 5});
            mutC(p, n, a, 0.3f, kTuning, {0, 1});          // Cosmic moves the tonic: never
            mutC(p, n, a, 0.5f, kVoicing, {0, 1, 2});
            mutC(p, n, a, 0.3f, kChordOct, {-1, 0, 1});
            mutF(p, n, a, kHarmDrift, 0.0f, 35.0f);
        }
      if (!lkMod)
      {
        // LFO rates (and gentle shapes) of the mod matrix.
        for (int l = 0; l < Move::kLfos; ++l)
        {
            mutF(p, n, a, kLfo1Rate + 2 * l, 0.005f, 0.3f);
            mutC(p, n, a, 0.3f, kLfo1Shape + 2 * l, {0, 1, 5});
        }
        // Mod slots: active ones change depth (and maybe destination) or switch off; empty
        // ones may get a gentle route while fewer than 3 are active (stacked routes would
        // swing the level too much). Only level-neutral destinations (Detune, Cutoff,
        // Layer, Shimmer): never Pitch, Reso, Pan, Width, Rev Send or Dly Fdbk.
        // A route from the XY pad (XY X / XY Y) is the player's: MUTATE neither counts nor changes it,
        // and never gives its slot a new route.
        auto xySlot = [&](int m) { const int s = p.whole(kM1Src + 3 * m); return s == Move::kSrcXyX || s == Move::kSrcXyY; };
        int routed = 0;
        for (int m = 0; m < Move::kSlots; ++m)
            if (p.whole(kM1Src + 3 * m) != 0 && p.whole(kM1Dst + 3 * m) != Move::kOff && !xySlot(m)) ++routed;
        for (int m = 0; m < Move::kSlots; ++m)
        {
            const int src = kM1Src + 3 * m, dst = src + 1, amt = src + 2;
            if (xySlot(m)) continue;
            const bool active = p.whole(src) != 0 && p.whole(dst) != Move::kOff;
            // A route to Horizon is a performance gesture (the Black Hole): MUTATE leaves it alone.
            if (active && p.whole(dst) == Move::kHorizon) continue;
            if (active)
            {
                if (rnd(n, src, 4) < a * 0.25f) { p.setPlain(amt, 0.0f); p.setPlain(src, 0.0f); p.setPlain(dst, 0.0f); --routed; continue; }
                if (p.whole(dst) == Move::kPitch) continue;   // a program's vibrato stays as it is
                mutC(p, n, a, 0.4f, dst, {Move::kDetune, Move::kCutoff, Move::kLayer, Move::kShimmer});
                mutF(p, n, a, amt, -25.0f, 25.0f);
            }
            else if (routed < 3 && rnd(n, src, 5) < a * 0.3f)
            {
                const int s = 1 + std::min(6, (int)(rnd(n, src, 6) * 7.0f));
                static const int dsts[4] = {Move::kDetune, Move::kCutoff, Move::kLayer, Move::kShimmer};
                const int d = dsts[std::min(3, (int)(rnd(n, dst, 6) * 4.0f))];
                const float r = rnd(n, amt, 6);
                const float depth = (10.0f + 15.0f * r) * (rnd(n, amt, 7) < 0.5f ? -1.0f : 1.0f);
                p.setPlain(amt, 0.0f);            // route first at depth 0, then the depth: no jump
                p.setPlain(src, (float)s); p.setPlain(dst, (float)d);
                p.setPlain(amt, depth * a);
                ++routed;
            }
        }
        // Pulse and Strum (only while they play): rhythm, shape and ring, not the tempo grid's
        // Poly ratios.
        if (p.plain(kPulseAmt) > 0.0f)
        {
            mutF(p, n, a, kPulseAmt, 30.0f, 80.0f);
            mutC(p, n, a, 0.4f, kPulseShape, {0, 1, 2, 3});
            mutF(p, n, a, kPulseWidth, 30.0f, 70.0f);
        }
        if (p.plain(kStrumAmt) > 0.0f)
        {
            mutF(p, n, a, kStrumAmt, 50.0f, 100.0f);
            mutC(p, n, a, 0.4f, kStrumMode, {0, 1, 2, 3});
            mutF(p, n, a, kStrumRing, 100.0f, 400.0f);
        }
        // The amp envelope's shape (Attack / Release times stay: the program's playing feel):
        // both curves, and Decay / Sustain only while Sustain is under 100 % (else the decay is silent).
        mutF(p, n, a, kAtkCurve, -20.0f, 60.0f);
        mutF(p, n, a, kRelCurve, -20.0f, 60.0f);
        if (p.plain(kAmpSus) < 100.0f)
        {
            mutF(p, n, a, kAmpSus, 40.0f, 90.0f);
            mutF(p, n, a, kAmpDecay, 800.0f, 6000.0f);
        }
      }
      if (dir != 0) leanTo(p, n, full, dir, prev);
    }
    // History: a press that changed something becomes the newest step; the redo steps after
    // the current position are dropped; a full history forgets its oldest step.
    bool changed = false;
    for (int i = 0; i < kNumParams && !changed; ++i)
        changed = i != kMutate && i != kMutBack && i != kMutFwd && p.norm(i) != before[i];
    if (changed)
    {
        if (pos_ == kHist)
        {
            for (int k = 1; k < kHist; ++k) hist_[k - 1] = hist_[k];
            pos_ = kHist - 1;
        }
        MutStep& e = hist_[pos_];
        for (int i = 0; i < kNumParams; ++i) { e.before[i] = before[i]; e.after[i] = p.norm(i); }
        steps_ = ++pos_;
        publish();
    }
}

// ---- Mut Dir ----------------------------------------------------------------------------
// The direction's parameters move from where they were before this press (prev, plain values) towards the
// direction's end of their range, 50..100 % of Mutate Amt of the way (log parameters in log steps): every
// press goes that way, a few presses arrive. Locks hold their families; a module's parameters move only while
// it plays (MUTATE never switches a module on). Darker / Brighter: filter, air, resonator, delay and noise
// tone, damping, shimmer (and Texture / Strings / Cosmos tone). Wider: spread, detune, ensemble, room size and
// mix (and the layers' widths). Calmer / Livelier: the filter LFO, vowel motion, feedback, drive, the
// matrix LFO rates, Evo Speed and Movement (and Pulse, drop density, star density).
template <class Port>
inline void Mutator::leanTo(Port& p, uint32_t n, float full, int dir, const float* prev)
{
    const bool lkOsc = p.on(kLockOsc), lkFlt = p.on(kLockFlt), lkFx = p.on(kLockFx), lkMod = p.on(kLockMod);
    auto lean = [&](int i, float target)
    {
        const mpc::Param& P = p.info(i);
        const float t = mpc::dsp::clamp(target, P.min, P.max), x = prev[i];
        const float f = full * (0.5f + 0.5f * rnd(n, i, 9));
        float v = x + f * (t - x);
        if (P.logarithmic && x > 0.0f && t > 0.0f) v = x * std::pow(t / x, f);
        p.setPlain(i, mpc::dsp::clamp(v, P.min, P.max));
    };
    const bool tex = p.plain(kTexMix) > 0.0f, str = p.plain(kStrMix) > 0.0f, cosm = p.on(kCosmosOn);
    const bool wat = p.on(kWaterOn), stars = p.on(kStarOn), city = p.on(kCityOn);
    if (dir == 1 || dir == 2)   // Darker / Brighter
    {
        const bool up = dir == 2;
        if (!lkFlt)
        {
            lean(kCutoff, up ? 9000.0f : 500.0f);
            lean(kAir, up ? 80.0f : 0.0f);
            if (p.plain(kResoMix) > 0.0f) lean(kResoBright, up ? 95.0f : 10.0f);
        }
        if (!lkFx)
        {
            lean(kRevDamp, up ? 5.0f : 90.0f);
            lean(kDlyTone, up ? 9000.0f : 800.0f);
            lean(kShimmer, up ? 50.0f : 0.0f);
            if (str) lean(kStrBright, up ? 95.0f : 10.0f);
            if (cosm) lean(kCosTone, up ? 85.0f : 15.0f);
            if (city) { lean(kCityTone, up ? 85.0f : 15.0f); lean(kCityDist, up ? 10.0f : 85.0f); }   // far = darker
        }
        if (!lkOsc)
        {
            lean(kNoiseTone, up ? 8000.0f : 400.0f);
            if (tex) lean(kTexTone, up ? 85.0f : 15.0f);
        }
    }
    else if (dir == 3)   // Wider
    {
        if (!lkOsc)
        {
            lean(kSpread, 100.0f);
            lean(kDetune, 25.0f);
            if (tex) lean(kTexWidth, 100.0f);
        }
        if (!lkFx)
        {
            lean(kEnsMix, 70.0f);
            lean(kEnsDepth, 85.0f);
            lean(kRevSize, 95.0f);
            lean(kRevMix, 60.0f);
            if (str) lean(kStrSpread, 100.0f);
            if (wat) lean(kWaterWidth, 100.0f);
            if (cosm) lean(kCosWidth, 100.0f);
            if (city) lean(kCityWidth, 100.0f);
            if (stars) lean(kStarWidth, 100.0f);
        }
    }
    else   // Calmer (4) / Livelier (5)
    {
        const bool up = dir == 5;
        if (!lkFlt)
        {
            lean(kLfoRate, up ? 0.6f : 0.01f);
            lean(kLfoDepth, up ? 60.0f : 0.0f);
            if (p.plain(kFmtMix) > 0.0f) lean(kVowelMove, up ? 70.0f : 0.0f);
        }
        if (!lkFx)
        {
            lean(kDlyFb, up ? 60.0f : 10.0f);
            lean(kDrive, up ? 30.0f : 0.0f);
            if (wat) lean(kDropDens, up ? 70.0f : 5.0f);
            if (city && p.plain(kEvtRate) > 0.0f) lean(kEvtRate, up ? 70.0f : 5.0f);
            if (cosm && p.plain(kWhistlers) > 0.0f) lean(kWhistlers, up ? 70.0f : 5.0f);   // 1.80: the Cosmos' events
            if (cosm && p.plain(kMagChorus) > 0.0f) lean(kMagChorus, up ? 70.0f : 5.0f);
        }
        if (!lkMod)
        {
            for (int l = 0; l < Move::kLfos; ++l) lean(kLfo1Rate + 2 * l, up ? 0.5f : 0.005f);
            lean(kEvoSpeed, up ? 70.0f : 0.0f);
            lean(kMovement, up ? 70.0f : 5.0f);
            if (p.plain(kPulseAmt) > 0.0f) lean(kPulseAmt, up ? 80.0f : 10.0f);
            if (stars) lean(kStarDens, up ? 70.0f : 10.0f);
        }
    }
}

// ---- history ------------------------------------------------------------------------
// Step k of the history: forward = set the parameters it changed to their values after it (redo),
// else back to their values before it (undo). Only the parameters that step changed are written,
// so later edits of other parameters stay. A mod route changes at depth 0 (depth first to 0, then
// source / destination, then the depth), like a press itself, so no route jumps in at full depth.
template <class Port>
inline void Mutator::apply(Port& p, int step, bool forward)
{
    const MutStep& e = hist_[step];
    const float* from = forward ? e.before : e.after;
    const float* to = forward ? e.after : e.before;
    bool slotAmt[kNumParams] = {};
    for (int m = 0; m < Move::kSlots; ++m)
    {
        const int src = kM1Src + 3 * m, dst = src + 1, amt = src + 2;
        slotAmt[amt] = true;
        if (from[src] != to[src] || from[dst] != to[dst]) p.setPlain(amt, 0.0f);
    }
    slotAmt[kMutate] = slotAmt[kMutBack] = slotAmt[kMutFwd] = true;   // buttons: never written here
    for (int i = kDuo; i < kNumParams; ++i) slotAmt[i] = true;        // nor DUO
    slotAmt[kSndType] = slotAmt[kSndPage] = slotAmt[kSound] = true;   // nor the SOUNDS page (a sound is a program change)
    for (int i = 0; i < kNumParams; ++i)
        if (!slotAmt[i] && from[i] != to[i]) p.setNorm(i, to[i]);
    for (int m = 0; m < Move::kSlots; ++m)
    {
        const int src = kM1Src + 3 * m, dst = src + 1, amt = src + 2;
        if (from[amt] != to[amt] || from[src] != to[src] || from[dst] != to[dst]) p.setNorm(amt, to[amt]);
    }
}

inline void Mutator::clear()
{
    steps_ = pos_ = 0;
    publish();
}

inline void Mutator::publish()
{
    posPend_.store(pos_, std::memory_order_relaxed);
    stepsPend_.store(steps_, std::memory_order_relaxed);
}

// The history belongs to the thread holding the press guard. Program changes, state
// loads and saves (UI / host thread, never the audio thread) wait for a press in progress.
inline bool Mutator::lock()
{
    for (int tries = 0; tries < 1000000; ++tries)
        if (enter()) return true;
    return false;
}

inline void Mutator::save(StateWriter& w) const
{
    w.u8(1);
    w.u8((uint32_t)steps_);
    w.u8((uint32_t)pos_);
    for (int k = 0; k < steps_; ++k)
    {
        const MutStep& e = hist_[k];
        int c = 0;
        for (int i = 0; i < kNumParams; ++i) c += e.before[i] != e.after[i];
        w.u16((uint32_t)c);
        for (int i = 0; i < kNumParams; ++i)
            if (e.before[i] != e.after[i])
            {
                w.u16((uint32_t)i);
                w.f32(e.before[i]); w.f32(e.after[i]);
            }
    }
}

template <class FromSchema>
inline bool Mutator::read(const uint8_t* data, size_t size, size_t at, size_t& q, FromSchema&& fromSchema, Loaded& in)
{
    const int steps = std::min((int)data[at + 1], kHist);
    q = at + 3;
    bool ok = data[at + 2] <= steps;
    for (int k = 0; k < steps && ok; ++k)
    {
        if (size < q + 2) { ok = false; break; }
        Step e;
        e.n = (int)data[q] | ((int)data[q + 1] << 8);
        q += 2;
        if (e.n > kNumParams || size < q + (size_t)e.n * 10) { ok = false; break; }
        for (int j = 0; j < e.n; ++j, q += 10)
        {
            const int i = (int)data[q] | ((int)data[q + 1] << 8);
            const float fb = StateCodec::getF(data + q + 2, 0.0f, 1.0f), fa = StateCodec::getF(data + q + 6, 0.0f, 1.0f);
            if (i >= kNumParams) { ok = false; break; }
            e.idx[j] = (uint16_t)i; e.b[j] = fromSchema(i, fb); e.a[j] = fromSchema(i, fa);
        }
        in.steps.push_back(e);
    }
    if (ok) in.pos = data[at + 2];
    else in.steps.clear();
    return ok;
}

template <class Port>
inline void Mutator::adopt(const Loaded& in, Port& p)
{
    steps_ = (int)in.steps.size();
    pos_ = steps_ > 0 ? in.pos : 0;
    for (int k = 0; k < steps_; ++k)
    {
        MutStep& e = hist_[k];
        for (int i = 0; i < kNumParams; ++i) e.before[i] = e.after[i] = p.norm(i);
        for (int j = 0; j < in.steps[(size_t)k].n; ++j)
        {
            e.before[in.steps[(size_t)k].idx[j]] = in.steps[(size_t)k].b[j];
            e.after[in.steps[(size_t)k].idx[j]] = in.steps[(size_t)k].a[j];
        }
    }
    publish();
}
