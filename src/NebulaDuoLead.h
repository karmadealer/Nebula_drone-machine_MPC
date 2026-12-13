// Nebula - 1.75 DUO: who leads the chords of the BED when no hand does. Progressions (Auto) and the
// ready-made pairs. Plain logic and tables: no host, no parameters, no memory allocated; the
// same input always gives the same chords. NebulaDuo.h feeds it once per 128-sample grid step.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// A chord is 1..7 (built on that note of the scale), 8 (Open: root and fifth) or 0 (silent).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nebduo
{
// ---- progressions -----------------------------------------------------------------------------------------------
static constexpr int kMaxSteps = 8;
struct Progression { const char* name; int n; int c[kMaxSteps]; };
static const Progression kProgressions[] = {
    {"Long Night",     4, {1, 1, 6, 6}},
    {"Slow Eclipse",   4, {1, 6, 4, 5}},
    {"Heavy Tide",     4, {1, 7, 6, 7}},
    {"Stone Stairs",   4, {1, 7, 6, 5}},
    {"First Light",    4, {6, 7, 1, 1}},
    {"Far Shore",      4, {1, 3, 7, 4}},
    {"Ash and Snow",   4, {1, 4, 6, 5}},
    {"Standing Giant", 8, {1, 1, 1, 6, 1, 1, 1, 7}},
    {"Cold Signal",    4, {1, 2, 1, 7}},
    {"Empty Throne",   4, {8, 6, 8, 4}},
    {"Slow Ascent",    4, {1, 3, 4, 6}},
    {"Long Way Home",  8, {1, 6, 3, 7, 4, 6, 5, 5}},
    {"Wander",         0, {}},   // chord 1 every fourth time, between them a path that changes
};
static constexpr int kNumProgressions = (int)(sizeof kProgressions / sizeof kProgressions[0]);
static const int kBarsOf[4] = {1, 2, 4, 8};   // Chord Bars
static constexpr int kTaps = 4;                // 1.81: Chord Bars "Taps": the chords move only on a step (NEW CHORD, Chord Pad)

inline int chordAt(int prog, int64_t step)
{
    const Progression& p = kProgressions[std::max(0, std::min(prog, kNumProgressions - 1))];
    if (step < 0) step = 0;
    if (p.n > 0) return p.c[step % p.n];
    static const int kPath[8][3] = {{6, 4, 5}, {6, 3, 7}, {4, 6, 7}, {3, 6, 4}, {7, 6, 5}, {6, 4, 7}, {3, 7, 4}, {4, 2, 5}};
    if (step % 4 == 0) return 1;
    uint32_t h = (uint32_t)(step / 4) * 0x9E3779B9u ^ 0x44554F31u;
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15;
    return kPath[(h >> 8) & 7][step % 4 - 1];
}

// Auto. While the song plays, the chord belongs to the song position (a locate or a loop lands on the right one); when
// it is stopped the walk goes on with its own clock at the tempo. A chord the player taps sounds at once: playing, up
// to the next chord line (tapped in the last quarter before a line, up to the one after it); stopped, for a whole chord
// time. Silent (RELEASE) stays silent until a tap or until the song starts.
// 1.81 taps (Chord Bars Taps): the chords stand still, also while the song plays; each step (next: a tap of NEW CHORD or
// of Chord Pad) moves to the progression's next chord at once, and wakes a silent BED. A tapped chord pad sounds until
// the next step. With taps false and no step the walk is the 1.75 one, chord for chord.
class AutoWalk
{
public:
    struct In { int prog, bars; bool playing; double bar, dBar; bool taps = false, next = false; };   // dBar = bars per tick; bar = the song position

    // sounding: the chord now (0 = silent). tap: the player chose it since the last tick. fresh: Auto was just switched on.
    int tick(const In& in, int sounding, bool tap, bool fresh)
    {
        const bool follow = in.playing && !in.taps;   // Taps: the song position does not move the chords
        const bool start = follow && !was_;
        was_ = follow;
        if (fresh) { prog_ = in.prog; bars_ = in.bars; pos_ = find(in.prog, sounding); step_ = until_ = -1; off_ = 0; }
        else if (in.prog != prog_) { prog_ = in.prog; pos_ = 0.0; step_ = until_ = -1; off_ = 0; }
        if (in.bars != bars_) { bars_ = in.bars; step_ = until_ = -1; }
        if (start) { step_ = until_ = -1; off_ = 0; }
        if (follow) pos_ = std::max(0.0, in.bar / (double)bars_);
        else if (!in.taps && sounding != 0 && !fresh) pos_ += in.dBar / (double)bars_;
        if (in.next)
        {   // 1.81: a step, at once
            pos_ = std::floor(pos_);
            ++off_;
            until_ = -1;
            step_ = (int64_t)std::floor(pos_) + off_;
            return chordAt(prog_, step_);
        }
        if (sounding == 0 && !start) return 0;
        int64_t step = (int64_t)std::floor(pos_) + off_;
        if (tap && !start)
        {
            if (!follow) pos_ = std::floor(pos_);
            from_ = step_ = step;
            until_ = step + (follow && pos_ - std::floor(pos_) > 0.75 ? 2 : 1);
            return sounding;
        }
        if (step == step_) return sounding;
        step_ = step;
        if (until_ >= 0 && step >= from_ && step < until_) return sounding;
        until_ = -1;
        return chordAt(prog_, step);
    }
    bool strong() const { return step_ % 4 == 0; }   // the first chord of a phrase speaks a little louder

private:
    static double find(int prog, int chord)
    {
        for (int s = 0; s < kMaxSteps; ++s) if (chordAt(prog, s) == chord) return (double)s;
        return 0.0;
    }
    double pos_ = 0.0;                          // in chords
    int64_t step_ = -1, from_ = 0, until_ = -1;
    int64_t off_ = 0;                           // 1.81: the steps taken (Taps) on top of the position
    int prog_ = 0, bars_ = 1;
    bool was_ = false;
};

// ---- ready-made pairs ---------------------------------------------------------------------------------------------
// root 0 = C. scale: 1 Minor, 2 Dorian, 3 Phrygian, 4 Lydian. lead: 0 Left Hand, 1 Pads, 2 Auto. bars: index
// into kBarsOf. vol: the BED's level, set by measured loudness so every BED sits about as far below its SOLO.
struct Pair
{
    const char* name; const char* solo; const char* bed;
    int root, scale, lead, prog, bars;
    bool pedal;
    float glide, drama, room, vol;   // ms, %, %, dB
    int oct;
};
static const Pair kPairs[] = {
    {"Colony at Dusk", "DST Colony Brass",  "COS Deep Space Drone",  2, 1, 2, 0, 1, true,  2500, 60, 40, -5, 0},
    {"Iron Horizon",   "DST Pyramid Hall",  "ABY Dark Matter",       0, 1, 2, 1, 2, true,  3000, 65, 40, -7.5f, 0},
    {"Last Beacon",    "DST Last Sunrise",  "COL Cosmic Choir",      9, 1, 2, 4, 1, false, 2500, 70, 45, -8.5f, 0},
    {"Deep Patrol",    "DST Neon Tower",    "DST Deep Sector",       4, 3, 2, 8, 1, true,  3500, 45, 35, -5.5f, 0},
    {"Far Horns",      "DST Soft Horns",    "FRZ Glacier Hymn",      7, 2, 2, 7, 1, false, 3000, 55, 45, -5, 0},
    {"Skyline Alone",  "DST Skyline",       "COS Event Horizon",     5, 1, 2, 2, 1, true,  2500, 60, 45, -6, 0},
    {"Final March",    "DST Final Flight",  "DST Memory Strings",    2, 1, 2, 3, 1, false, 1800, 75, 40, -7, 0},
    {"Night Reed",     "DST Midnight Reed", "MOV Gravity Well",     11, 1, 2, 6, 2, true,  3500, 40, 50, -1.5f, 0},
    {"Two Hands",      "DST Colony Brass",  "SUB Deep Floor",        0, 1, 0, 0, 1, true,  1500, 65, 40, -7.5f, 0},
    {"Frozen Choir",   "DST Frozen Glass",  "FRZ Ice Cathedral",     6, 1, 2, 11, 1, false, 3000, 60, 40, -6, 0},
    {"Sunken Bells",   "DST Polar Bells",   "ABY Sunken Choir",      4, 2, 2, 5, 1, true,  3000, 55, 35, -4.5f, 0},
    {"Open Sky",       "NEB Soft Glow",     "SKY Tide Swell",        5, 4, 2, 8, 2, true,  3000, 70, 30, -8, 0},
};
static constexpr int kNumPairs = (int)(sizeof kPairs / sizeof kPairs[0]);
}   // namespace nebduo
