// Nebula - 1.76 modulation examples (pages MOD 1-4 and MOD 5-8): one tap fills a free mod slot and a free LFO with a
// ready-made movement; another tap, OFF or KEEP ends it. Member functions of class Nebula (Nebula.cpp).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Example (kExample) is what the player asks for, exSlot_ / Example In (kExIn) where it landed: 0 none, 1..6 the slot,
// kExNoRoom = no free slot or LFO. Slots 7 / 8 are never taken (the XY pad's in the factory programs). What the slot
// and the LFO held is kept as exact normalised values (exBak_, saved with the project), so OFF puts back every bit.
// An example is tried on, not part of the sound: a program, a scene or a journey replaces it (exDrop: the glide moves
// the slot to its own values), MUTATE and its history take it off first (exOff), KEEP leaves it in the sound (exDrop).
// No example: one atomic load per block, nothing written, bit for bit 1.75.
#pragma once

namespace nebex
{
struct Example { const char* name; int shape; float hz; int div; int dst; float depth; };   // div >= 0: LFO Sync On
static constexpr int kN = 8;
static const Example kEx[kN] = {
    {"Breath",  Move::kSine,   0.14f, -1, Move::kVolume,  55.0f},   // louder and softer, 7 s
    {"Wave",    Move::kSine,   0.12f, -1, Move::kCutoff, 100.0f},   // brighter and darker, 8 s
    {"Sway",    Move::kSine,   0.14f, -1, Move::kPan,    100.0f},   // left and right, 7 s
    {"Drift",   Move::kSmooth, 0.50f, -1, Move::kPitch,   12.0f},   // the tuning wanders
    {"Tremolo", Move::kSine,   4.50f, -1, Move::kVolume,  40.0f},
    {"Vibrato", Move::kSine,   4.80f, -1, Move::kPitch,    9.0f},
    {"Flicker", Move::kSH,     4.00f, -1, Move::kVolume,  45.0f},   // random level, like a candle
    {"Pulse",   Move::kSaw,    2.00f,  5, Move::kVolume, -45.0f},   // every 1/4 of the MPC: loud, then falling
};
}

inline void Nebula::exDrop()
{
    if ((exSlot_.load(std::memory_order_relaxed) == 0 && getInt(kExample) == 0)) return;
    exSlot_.store(0, std::memory_order_relaxed);
    exOn_.store(0, std::memory_order_relaxed);
    quiet(kExample, 0.0f); quiet(kExIn, 0.0f);
    dispReq_ = true;
}

// The parameters an example fills: the slot's three, then LFO Shape, Rate, Sync, Div.
inline void Nebula::exParams(int slot, int lfo, int* p)
{
    for (int k = 0; k < 3; ++k) p[k] = kM1Src + 3 * (slot - 1) + k;
    p[3] = kLfo1Shape + 2 * lfo; p[4] = p[3] + 1;
    p[5] = kLfo1Sync + 2 * lfo; p[6] = p[5] + 1;
}

// Takes the example off: slot and LFO as they were (the LFO stays if the player has routed it elsewhere meanwhile).
inline void Nebula::exOff()
{
    const int s = exSlot_.load(std::memory_order_acquire);
    if (s >= 1 && s <= kExSlots)
    {
        const int lfo = exLfo_.load(std::memory_order_relaxed);
        int p[kExVals];
        exParams(s, lfo, p);
        bool shared = false;
        for (int m = 0; m < Move::kSlots; ++m) shared = shared || (m != s - 1 && getInt(kM1Src + 3 * m) == lfo + 1);
        for (int k = 0; k < (shared ? 3 : kExVals); ++k)
            values_[(size_t)p[k]]->store(exBak_[k].load(std::memory_order_relaxed), std::memory_order_relaxed);
        exGlide_.store(true, std::memory_order_release);
    }
    exDrop();
}

// Audio thread, between blocks.
inline void Nebula::exGo(int e)
{
    exOff();
    if (e < 1 || e > nebex::kN) return;
    int slot = 0, lfo = -1;
    for (int pass = 0; pass < 2 && slot == 0; ++pass)   // an untouched slot first, then one that is half set up
        for (int m = 0; m < kExSlots && slot == 0; ++m)
        {
            const bool src = getInt(kM1Src + 3 * m) != 0, dst = getInt(kM1Dst + 3 * m) != 0;
            if (pass == 0 ? !src && !dst : !src || !dst) slot = m + 1;
        }
    for (int l = Move::kLfos - 1; l >= 0 && lfo < 0; --l)
    {
        bool used = false;
        for (int m = 0; m < Move::kSlots; ++m) used = used || (m != slot - 1 && getInt(kM1Src + 3 * m) == l + 1);
        if (!used) lfo = l;
    }
    dispReq_ = true;
    if (slot == 0 || lfo < 0 || live_.journeyRuns())   // a journey rewrites the slots on its way
    {
        exSlot_.store(kExNoRoom, std::memory_order_relaxed);
        quiet(kExample, 0.0f); quiet(kExIn, (float)kExNoRoom);
        return;
    }
    int p[kExVals];
    exParams(slot, lfo, p);
    for (int k = 0; k < kExVals; ++k) exBak_[k].store(getNormalised(p[k]), std::memory_order_relaxed);
    exLfo_.store(lfo, std::memory_order_relaxed);
    const nebex::Example& x = nebex::kEx[e - 1];
    quiet(p[0], (float)(lfo + 1)); quiet(p[1], (float)x.dst); quiet(p[2], x.depth);
    quiet(p[3], (float)x.shape); quiet(p[4], x.hz);
    quiet(p[5], x.div >= 0 ? 1.0f : 0.0f);
    if (x.div >= 0) quiet(p[6], (float)x.div);
    mod_.restartLfo(lfo);   // from the start of its shape
    exSlot_.store(slot, std::memory_order_release);
    exOn_.store(e, std::memory_order_relaxed);
    quiet(kExample, (float)e); quiet(kExIn, (float)slot);
    exGlide_.store(true, std::memory_order_release);
}

// Audio thread, start of every block: a tap (after a program or scene glide, which still writes the slots).
inline void Nebula::exTick()
{
    if (exReq_.load(std::memory_order_relaxed) >= 0 && (!live_.gliding() || live_.journeyRuns()))
    {
        const int r = exReq_.exchange(-1, std::memory_order_acq_rel);
        if (r == kExKeepReq) exDrop();
        else if (r >= 0 && (r == 0 || r != exOn_.load(std::memory_order_relaxed))) exGo(r);   // the same one again (an echo, automation) keeps what the player turned
    }
    // The slot emptied from outside (the same program chosen again): no example any more.
    const int s = exSlot_.load(std::memory_order_relaxed);
    if (s >= 1 && s <= kExSlots && getInt(kM1Src + 3 * (s - 1)) == 0 && getInt(kM1Dst + 3 * (s - 1)) == 0) exDrop();
}

// Any thread: the player's hand (not a project, not a program).
inline void Nebula::exChanged(int index, float plain)
{
    if (index == kExample) exReq_.store((int)std::lround(plain), std::memory_order_release);
    else if (index == kExIn) quiet(kExIn, (float)exSlot_.load(std::memory_order_relaxed));   // shows, never sets
    else if (plain >= 0.5f) { quiet(kExKeep, 0.0f); exReq_.store(kExKeepReq, std::memory_order_release); }
    requestDisplayUpdate();
}

// An opened instance or a loaded project: nothing is asked for; a tap that had not landed is forgotten.
inline void Nebula::exReset()
{
    exReq_.store(-1, std::memory_order_relaxed);
    quiet(kExKeep, 0.0f);
    const int s = exSlot_.load(std::memory_order_relaxed);
    if (s < 1 || s > kExSlots || getInt(kExample) == 0) { exSlot_.store(0, std::memory_order_relaxed); quiet(kExample, 0.0f); quiet(kExIn, 0.0f); }
    else quiet(kExIn, (float)s);
    exOn_.store(getInt(kExample), std::memory_order_relaxed);
}

// Project (v54): u8 1, u8 slot (0 none), u8 LFO, 7 x f32 (what they held).
inline void Nebula::exSave(std::vector<uint8_t>& out) const
{
    const int s = exSlot_.load(std::memory_order_acquire);
    out.push_back(1);
    out.push_back((uint8_t)(s <= kExSlots ? s : 0));
    out.push_back((uint8_t)exLfo_.load(std::memory_order_relaxed));
    for (const auto& b : exBak_) { const float f = b.load(std::memory_order_relaxed); uint32_t u; std::memcpy(&u, &f, 4); StateCodec::put32(out, u); }
}

inline void Nebula::exLoad(const uint8_t* d, size_t size)
{
    int s = 0;
    if (size >= 3 + 4 * (size_t)kExVals && d[0] == 1 && d[1] <= kExSlots && d[2] < Move::kLfos)
    {
        s = d[1];
        exLfo_.store(d[2], std::memory_order_relaxed);
        for (int k = 0; k < kExVals; ++k) exBak_[k].store(StateCodec::getF(d + 3 + 4 * k, 0.0f, 1.0f), std::memory_order_relaxed);
    }
    exSlot_.store(s, std::memory_order_release);
}
