// Nebula - 1.75 DUO: who leads the chords of the BED when no hand does. Progressions (Auto), the ear that follows the
// solo (Follow) and the ready-made pairs. Plain logic and tables: no host, no parameters, no memory allocated; the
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
class AutoWalk
{
public:
    struct In { int prog, bars; bool playing; double bar, dBar; };   // dBar = bars per tick; bar = the song position

    // sounding: the chord now (0 = silent). tap: the player chose it since the last tick. fresh: Auto was just switched on.
    int tick(const In& in, int sounding, bool tap, bool fresh)
    {
        const bool start = in.playing && !was_;
        was_ = in.playing;
        if (fresh) { prog_ = in.prog; bars_ = in.bars; pos_ = find(in.prog, sounding); step_ = until_ = -1; }
        else if (in.prog != prog_) { prog_ = in.prog; pos_ = 0.0; step_ = until_ = -1; }
        if (in.bars != bars_) { bars_ = in.bars; step_ = until_ = -1; }
        if (start) step_ = until_ = -1;
        if (in.playing) pos_ = std::max(0.0, in.bar / (double)bars_);
        else if (sounding != 0 && !fresh) pos_ += in.dBar / (double)bars_;
        if (sounding == 0 && !start) return 0;
        int64_t step = (int64_t)std::floor(pos_);
        if (tap && !start)
        {
            if (!in.playing) pos_ = (double)step;
            from_ = step_ = step;
            until_ = step + (in.playing && pos_ - (double)step > 0.75 ? 2 : 1);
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
    int prog_ = 0, bars_ = 1;
    bool was_ = false;
};

// Follow. The note of the solo pressed last and still down leads. Once it is held (passing notes do not count) and the
// chord has had its time, the BED moves to a chord of the key that contains it. Among the two or three that do, the
// choice goes by: the step from the chord before (common tones, strong moves of the root), what the melody played in the
// last seconds, the other keys held, and home (chord 1) after some time away. A note that is already in the chord leaves
// it alone, until the chord has stayed four times as long: then it moves under the note.
// onBar (the song plays): the choice is made at a bar line, for the note held there (0.4 s at least, so a run passes
// by). Tried on written-out melodies: their longer notes are in the chord about 80 % of the time, against 55 % when the
// BED answers each note late. Not onBar: a note counts as held when it is longer than the player's last ones (0.5 - 1 s).
class Follow
{
public:
    struct In { double dt, stay; bool onBar; double sinceLine; };   // seconds

    void clear() { n_ = 0; std::fill(w_, w_ + 12, 0.0f); age_ = 0.0; prev_ = 0; away_ = 0; len_[0] = len_[1] = 0.0; }
    void noteOn(int note)
    {
        drop(note);
        if (n_ > 0) ended(k_[n_ - 1].t);   // legato: the note before ends here
        if (n_ == kKeys) { std::copy(k_ + 1, k_ + kKeys, k_); --n_; }
        k_[n_++] = {note, 0.0};
    }
    void drop(int note)
    {
        int j = 0;
        if (n_ > 0 && k_[n_ - 1].note == note) ended(k_[n_ - 1].t);
        for (int i = 0; i < n_; ++i) if (k_[i].note != note) k_[j++] = k_[i];
        n_ = j;
    }
    template <class Down> void prune(Down down)
    {
        for (int i = n_ - 1; i >= 0; --i) if (!down(k_[i].note)) drop(k_[i].note);
    }
    void changed(int from) { if (from != 0) prev_ = from; age_ = 0.0; }   // a chord started (chosen here or tapped)

    // now: the chord that sounds (1..8). pcs[c - 1] = the three pitch classes of chord c above the key's root.
    // Returns the chord to play (now = stay).
    int tick(const In& in, int now, const int (*pcs)[3], int root)
    {
        age_ += in.dt;
        const float keep = (float)(1.0 - in.dt / 5.0);   // the melody of the last ~5 s
        for (float& w : w_) w *= keep;
        for (int i = 0; i < n_; ++i) k_[i].t += in.dt;
        if (n_ == 0) return now;
        const int lead = rel(k_[n_ - 1].note, root);
        w_[lead] += (float)in.dt;
        if (age_ < in.stay - (in.onBar ? 0.25 : 0.0)) return now;
        const double held = k_[n_ - 1].t;
        if (in.onBar ? held < 0.4 || in.sinceLine < 0.1 || in.sinceLine > 0.8
                     : held < std::max(0.5, std::min(1.0, 1.15 * std::min(len_[0], len_[1])))) return now;
        if (has(pcs[now - 1], lead) && age_ < 4.0 * in.stay - (in.onBar ? 0.25 : 0.0)) return now;
        const int c = choose(lead, now, pcs, root);
        if (c != now) away_ = c == 1 ? 0 : away_ + 1;
        return c;
    }

private:
    static constexpr int kKeys = 8;
    struct Key { int note; double t; };
    void ended(double t) { len_[1] = len_[0]; len_[0] = t; }
    static int rel(int note, int root) { return ((note - root) % 12 + 12) % 12; }
    static bool has(const int* ch, int pc) { return ch[0] == pc || ch[1] == pc || ch[2] == pc; }

    int choose(int lead, int now, const int (*pcs)[3], int root) const
    {
        // How well the root moves from one chord to the next, by scale steps up (0..6): a third down and a fourth up are
        // the strongest, then the neighbours.
        static const float kMove[7] = {0.0f, 0.60f, 0.45f, 0.85f, 0.45f, 1.00f, 0.65f};
        static const float kHome[7] = {0.40f, -0.30f, 0.25f, 0.35f, 0.15f, 0.45f, 0.25f};   // how much the chord says in a dark key
        static const float kTone[3] = {0.35f, 0.55f, 0.45f};                                // the note as root, third, fifth
        float sum = 1.0e-6f;
        for (float w : w_) sum += w;
        const int at = now == 8 ? 1 : now;
        int best = now;
        float top = -1.0e9f;
        for (int c = 1; c <= 7; ++c)
        {
            const int* ch = pcs[c - 1];
            if (c == at || !has(ch, lead)) continue;
            float s = kMove[(c - at + 7) % 7] + kHome[c - 1];
            for (int k = 0; k < 3; ++k)
            {
                if (ch[k] == lead) s += kTone[k];
                if (has(pcs[now - 1], ch[k])) s += 0.15f;
            }
            for (int pc = 0; pc < 12; ++pc)
            {
                const float w = w_[pc] / sum;
                if (has(ch, pc)) s += 0.9f * w;
                else if (has(ch, (pc + 11) % 12)) s -= 0.6f * w;   // a semitone above a chord note: it would rub
            }
            for (int i = 0; i + 1 < n_; ++i) s += has(ch, rel(k_[i].note, root)) ? 0.4f : -0.3f;
            if (c == prev_ && c != 1) s -= 0.35f;                  // not to and fro
            if (c == 1) s += 0.12f * (float)std::min(away_, 5) + (lead == 0 && (at == 5 || at == 7) ? 0.6f : 0.0f);   // the way home
            if (s > top) { top = s; best = c; }
        }
        return best;
    }

    Key k_[kKeys] = {};
    int n_ = 0, prev_ = 0, away_ = 0;
    float w_[12] = {};
    double age_ = 0.0, len_[2] = {};   // how long the last two notes were
};

// ---- ready-made pairs ---------------------------------------------------------------------------------------------
// root 0 = C. scale: 1 Minor, 2 Dorian, 3 Phrygian, 4 Lydian. lead: 0 Left Hand, 1 Pads, 2 Auto, 3 Follow. bars: index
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
    {"Colony at Dusk", "DST Colony Brass",  "COS Deep Space Drone",  2, 1, 3, 0, 0, true,  2500, 60, 40, -5, 0},
    {"Iron Horizon",   "DST Pyramid Hall",  "ABY Dark Matter",       0, 1, 2, 1, 2, true,  3000, 65, 40, -7.5f, 0},
    {"Last Beacon",    "DST Last Sunrise",  "COL Cosmic Choir",      9, 1, 2, 4, 1, false, 2500, 70, 45, -8.5f, 0},
    {"Deep Patrol",    "DST Neon Tower",    "DST Deep Sector",       4, 3, 2, 8, 1, true,  3500, 45, 35, -5.5f, 0},
    {"Far Horns",      "DST Soft Horns",    "FRZ Glacier Hymn",      7, 2, 3, 0, 0, false, 3000, 55, 45, -5, 0},
    {"Skyline Alone",  "DST Skyline",       "COS Event Horizon",     5, 1, 3, 0, 0, true,  2500, 60, 45, -6, 0},
    {"Final March",    "DST Final Flight",  "DST Memory Strings",    2, 1, 2, 3, 1, false, 1800, 75, 40, -7, 0},
    {"Night Reed",     "DST Midnight Reed", "MOV Gravity Well",     11, 1, 3, 0, 1, true,  3500, 40, 50, -1.5f, 0},
    {"Two Hands",      "DST Colony Brass",  "SUB Deep Floor",        0, 1, 0, 0, 1, true,  1500, 65, 40, -7.5f, 0},
    {"Frozen Choir",   "DST Frozen Glass",  "FRZ Ice Cathedral",     6, 1, 2, 11, 1, false, 3000, 60, 40, -6, 0},
    {"Sunken Bells",   "DST Polar Bells",   "ABY Sunken Choir",      4, 2, 2, 5, 1, true,  3000, 55, 35, -4.5f, 0},
    {"Open Sky",       "NEB Soft Glow",     "SKY Tide Swell",        5, 4, 3, 0, 0, true,  3000, 70, 30, -8, 0},
};
static constexpr int kNumPairs = (int)(sizeof kPairs / sizeof kPairs[0]);
}   // namespace nebduo
