// Nebula - harmony & tuning (Phase 3). Pure functions and tables: no state, no clocks.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Drone Voices add chord tones above (or below) every sounding note. A chord is a list of
// semitone offsets from the played note. With a Scale set, each tone is moved to the nearest
// scale note (ties go to the more consonant interval). Harmonic Drift changes one tone at a
// time at slow "harmony steps" derived from the evolution clock, so it is deterministic,
// recallable, follows Orbit and stops with Evo Freeze. Stability limits how dissonant a
// drifted tone may be (100 % = only octaves and fifths).
// Tuning: Equal; Just (5-limit ratios: played notes relative to the Root, chord tones pure
// relative to their played note); Cosmic (as Just, but the tonic is a planetary tone after
// Hans Cousto's "Cosmic Octave": f = 2^n / T, T = orbital period in seconds).
#pragma once

#include "dsp/math.h"
#include <cmath>
#include <cstdint>

namespace nebula {

struct Harmony
{
    static constexpr int kMaxTones = 4;      // chord tones added per note (besides the note itself)
    static constexpr int kNumChords = 13;
    static constexpr int kNumScales = 6;
    static constexpr int kNumPlanets = 12;

    struct Chord { int n; int t[kMaxTones]; };

    static const Chord& chord(int i)
    {
        static const Chord kChords[kNumChords] = {
            {0, {}},                // Off
            {1, {7}},               // 5th
            {1, {12}},              // Oct
            {2, {7, 12}},           // 5th+Oct
            {2, {2, 7}},            // Sus2
            {2, {5, 7}},            // Sus4
            {1, {-12}},             // Oct down
            {2, {3, 7}},            // Minor
            {3, {3, 7, 10}},        // m7
            {4, {3, 7, 10, 14}},    // min9
            {3, {4, 7, 11}},        // maj7
            {3, {4, 7, 14}},        // add9
            {3, {5, 10, 15}},       // Quartal
        };
        return kChords[i < 0 ? 0 : (i >= kNumChords ? kNumChords - 1 : i)];
    }

    // Scale masks (bit k = pitch class k above the root). 0 = Free (no quantising).
    static uint16_t scaleMask(int s)
    {
        static const uint16_t kMasks[kNumScales] = {
            0,
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   // natural minor
            (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),   // Dorian
            (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),   // Phrygian
            (1 << 0) | (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11),   // Lydian
            (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),                         // minor pentatonic
        };
        return kMasks[s < 0 ? 0 : (s >= kNumScales ? kNumScales - 1 : s)];
    }

    static int pc(int x) { return ((x % 12) + 12) % 12; }

    // Dissonance rank of an interval class: 0 unison/octave, 1 fifth, 2 fourth, 3 thirds/sixths,
    // 4 minor sixth, 5 seconds/minor seventh, 7 major seventh, 8 tritone, 9 minor second.
    static int dissonance(int semis)
    {
        static const int kD[12] = {0, 9, 5, 3, 3, 2, 8, 1, 4, 3, 5, 7};
        return kD[pc(semis)];
    }

    static bool inScale(uint16_t mask, int root, int pitch) { return mask == 0 || ((mask >> pc(pitch - root)) & 1); }

    // Offset from the played note, moved to the nearest scale note (ties: more consonant).
    static int snap(int note, int off, uint16_t mask, int root)
    {
        if (inScale(mask, root, note + off)) return off;
        for (int d = 1; d <= 3; ++d)
        {
            const bool dn = inScale(mask, root, note + off - d), up = inScale(mask, root, note + off + d);
            if (dn && up) return dissonance(off - d) <= dissonance(off + d) ? off - d : off + d;
            if (dn) return off - d;
            if (up) return off + d;
        }
        return off;
    }

    // Final tone list for one note: chord, voicing, octave shift, scale, harmonic-drift step.
    // u0..u2 in [0, 1) are the step's deterministic random numbers; drift = probability that the
    // step alters the chord; stab = Harmonic Stability (limits the drifted tone's dissonance).
    static int tones(int note, int chordIdx, int voicing, int octShift, uint16_t mask, int root,
                     float drift, float stab, float u0, float u1, float u2, int* out)
    {
        const Chord& c = chord(chordIdx);
        int t[kMaxTones + 1], n = 0;
        for (int i = 0; i < c.n; ++i)
        {
            int o = c.t[i];
            // Open: the lowest added tone goes up an octave (2+ tones). Wide: every other one.
            if (voicing == 1 && c.n >= 2 && i == 0 && o > 0) o += 12;
            if (voicing == 2 && (i % 2) == 0 && o > 0) o += 12;
            t[n++] = o + 12 * octShift;
        }
        for (int i = 0; i < n; ++i) t[i] = snap(note, t[i], mask, root);

        if (drift > 0.0f && u0 < drift)
        {
            // Pick a tone to replace, or add one (Off / single-tone chords may grow by one).
            const int slot = (int)(u1 * (float)(n < 2 ? n + 1 : n));
            static const int kCand[] = {-12, -5, 2, 3, 4, 5, 7, 8, 9, 10, 12, 14, 15, 16, 17, 19, 24};
            const int maxD = 1 + (int)((1.0f - stab) * 8.0f + 0.5f);   // stab 1: fifths/octaves only
            int cand[24], m = 0;
            for (int k : kCand)
            {
                const int o = snap(note, k, mask, root);
                if (o == 0 || dissonance(o) > maxD) continue;
                bool ok = true;
                for (int i = 0; i < n; ++i)
                {
                    if (i == slot) continue;
                    const int dd = o - t[i];
                    if (dd == 0 || (stab > 0.5f && (dd == 1 || dd == -1))) { ok = false; break; }
                    if (dissonance(dd) > maxD + 1) { ok = false; break; }
                }
                if (slot < n && o == t[slot]) ok = false;
                if (ok && m < 24) cand[m++] = o;
            }
            // Octave moves of the replaced tone (always consonant voice leading).
            if (slot < n)
                for (int s = -12; s <= 12; s += 24)
                {
                    const int o = t[slot] + s;
                    if (o == 0 || o < -12 || o > 26) continue;
                    bool dup = false;
                    for (int i = 0; i < n; ++i) if (i != slot && t[i] == o) dup = true;
                    if (!dup && m < 24) cand[m++] = o;
                }
            if (m > 0)
            {
                const int o = cand[(int)(u2 * (float)m) % m];
                if (slot < n) t[slot] = o; else t[n++] = o;
            }
        }
        // Remove duplicates and the played note itself.
        int k = 0;
        for (int i = 0; i < n; ++i)
        {
            if (t[i] == 0) continue;
            bool dup = false;
            for (int j = 0; j < k; ++j) if (out[j] == t[i]) dup = true;
            if (!dup && k < kMaxTones + 1) out[k++] = t[i];
        }
        return k;
    }

    // 5-limit just ratios as cent deviations from equal temperament, per interval class.
    // 1/1 16/15 9/8 6/5 5/4 4/3 45/32 3/2 8/5 5/3 9/5 15/8
    static float justDev(int semis)
    {
        static const float kDev[12] = {0.0f, 11.731f, 3.910f, 15.641f, -13.686f, -1.955f,
                                       -9.776f, 1.955f, 13.686f, -15.641f, 17.596f, -11.731f};
        return kDev[pc(semis)];
    }

    // Planetary tone of the "Cosmic Octave": f = 2^n / T. Returns the tonic pitch class
    // (0 = C) and its deviation from equal temperament (A4 = 440 Hz) in cents (-50..+50).
    static void planet(int p, int& pitchClass, float& cents)
    {
        static const double kDays[kNumPlanets] = {
            365.242199,       // Earth year (tropical)
            1.0,              // Earth day (mean solar day)
            29.530589,        // synodic month (Moon)
            25920.0 * 365.242199,   // Platonic year
            87.969, 224.701, 686.980, 4332.59, 10759.22, 30685.4, 60189.0, 90560.0,   // Mercury..Pluto
        };
        const double T = kDays[p < 0 ? 0 : (p >= kNumPlanets ? kNumPlanets - 1 : p)] * 86400.0;
        const double midi = 69.0 + 12.0 * std::log2((1.0 / T) / 440.0);   // octave transposition is free
        const double r = std::floor(midi + 0.5);
        pitchClass = pc((int)r);
        cents = (float)((midi - r) * 100.0);
    }
};

} // namespace nebula
