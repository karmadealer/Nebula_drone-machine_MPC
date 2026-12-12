// ChordProgression: the chord progression of the drone (Chord Prog, Prog Bars, Prog Glide, Prog Mode), a support
// class of the voice synthesis, owned by the VoiceEngine.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
//   clock      once per 32-sample chunk (tick()): the step (chord) from the song position while the MPC plays
//              (the same bar = the same chord), else from its own clock at the tempo
//   Parallel   the target is the scale degree's interval from the root in the current Scale (Free = major,
//              a 5-note scale = natural minor), folded to -5 .. +6 semitones so the drone stays in its
//              register; cents() glides there and is added to every voice's pitch
//   Diatonic   dia(): each voice and chord tone moves by its own number of semitones inside the implied
//              7-note scale (shift(), targets()); the layers in the key move their pitch classes instead
//   layers     lay() / layT(): the Parallel shift of the key layers (Stars, Water, Strings, Hawking sparks),
//              0 in Diatonic and Off, gliding like cents()
// Off: the target is 0 and nothing is added once it got there.
#pragma once

#include "NebulaTypes.h"
#include "NebulaHarmony.h"
#include "NebulaSources.h"   // hash

#include <cmath>
#include <cstdint>

class ChordProgression
{
public:
    // A new start (program, project): no step, at the root.
    void reset()
    {
        pos_ = 0.0; step_ = -1; cents_ = t_ = 0.0f;
        lay_ = layT_ = 0.0f;
        deg_ = semis_ = fold_ = 0; dia_ = false;
    }
    // Chord Prog changed: the next tick takes a new step; restartFree = the free clock starts from 0.
    void patternChange(bool restartFree) { step_ = -1; if (restartFree) pos_ = 0.0; }

    float cents() const { return cents_; }   // the drone's shift (cents), gliding
    float lay() const { return lay_; }       // the key layers' shift (cents), gliding
    float layT() const { return layT_; }     // and its target
    bool dia() const { return dia_; }        // Diatonic and a step is playing: the voices get their own shifts
    int deg() const { return deg_; }         // the scale degree of the step playing (0 = I)

    // Once per chunk.
    void tick(const VoiceControls& vc, const MusicContext& m, const VoiceClock& k)
    {
        if (vc.progPat != 0)
        {
            double pos;
            if (k.song && k.ppqPerSample > 0.0)
            {
                const double ppq = k.blockPpq + (double)(k.clock - k.blockClock) * k.ppqPerSample;
                pos = ppq / ((k.beatsPerBar > 0.0 ? k.beatsPerBar : 4.0) * (double)vc.progBars) + 1.0e-7;
                pos_ = pos;
            }
            else
            {
                pos = pos_;
                pos_ += vc.progStepPerChunk;
            }
            const int64_t step = (int64_t)std::floor(pos < 0.0 ? 0.0 : pos);
            if (step != step_)
            {
                step_ = step;
                static const int kPat[8][8] = {{0, 3}, {0, 4}, {0, 5, 3, 4}, {0, 3, 5, 4}, {0, 5, 2, 6}, {1, 4, 0, 0},
                                               {0, 3, 6, 2, 5, 1, 4, 0}, {0}};
                static const int kLen[8] = {2, 2, 4, 4, 4, 4, 8, 1};
                const int p = vc.progPat - 1;
                int deg;
                if (p == 7)   // Drift: I, IV, V or vi, from a hash of the step (step 0 = I)
                {
                    static const int kD[4] = {0, 3, 4, 5};
                    deg = step == 0 ? 0 : kD[nebula::Sources::hash((uint32_t)step * 0x9E3779B9u ^ 0x50524F47u) >> 30];
                }
                else deg = kPat[p][(int)(step % kLen[p])];
                deg_ = deg;
                scale(m);
                semis_ = pcs_[deg % 7] + fold_;
                t_ = 100.0f * (float)semis_;
            }
        }
        else { t_ = 0.0f; step_ = -1; deg_ = 0; semis_ = 0; fold_ = 0; }
        dia_ = vc.progDia && vc.progPat != 0 && step_ >= 0;   // (the harmony's assignTones sets the voices' targets)
        if (dia_)   // Diatonic follows a Root / Scale change at once (Parallel waits for the next chord)
        {
            scale(m);
            semis_ = pcs_[deg_ % 7] + fold_;
            t_ = 100.0f * (float)semis_;
        }
        if (cents_ != t_)
        {
            cents_ += vc.progCoef * (t_ - cents_);
            if (std::fabs(t_ - cents_) < 0.01f) cents_ = t_;
        }
        // The layers in the key move with a Parallel progression (Diatonic: their pitch classes move instead;
        // Off: back to 0). The same glide as cents(), so in Parallel the two are equal.
        layT_ = dia_ ? 0.0f : t_;
        if (lay_ != layT_)
        {
            lay_ += vc.progCoef * (layT_ - lay_);
            if (std::fabs(layT_ - lay_) < 0.01f) lay_ = layT_;
        }
        // The Strings read lay() from their tick ring (they glide on their 128 grid).
    }

    // How far a pitch moves in Diatonic mode: deg_ scale steps up from its scale note (a note outside the scale
    // moves with the scale note below it), with the same fold as the parallel shift.
    int shift(int pitch, const MusicContext& m) const
    {
        const int i = idx_[nebula::Harmony::pc(pitch - m.root)];
        const int j = i + deg_ % 7;
        return pcs_[j % 7] + (j >= 7 ? 12 : 0) - pcs_[i] + fold_;
    }
    // A pitch where the progression puts it (Diatonic), else unchanged.
    int pc(int pitch, const MusicContext& m) const { return dia_ ? pitch + shift(pitch, m) : pitch; }

    // The Diatonic targets of a voice and its chord tones (cents beyond cents() / the slot's c). Just / Cosmic:
    // the moved note is just to the Root, a moved chord tone pure over the moved note. Parallel or no step: 0
    // (gliding back). snapNow (note on): the voice starts at its target.
    template <class V>
    void targets(V& v, bool snapNow, const MusicContext& m) const
    {
        if (!dia_ || v.note < 0)
        {
            v.diaT = 0.0f;
            for (auto& s : v.slots) s.diaT = 0.0f;
            if (snapNow) v.dia = 0.0f;
            return;
        }
        const bool just = m.tuning != 0;
        const int dn = shift(v.note, m);
        v.diaT = 100.0f * (float)(dn - semis_)
               + (just ? nebula::Harmony::justDev(v.note + dn - m.centerPc) - nebula::Harmony::justDev(v.note - m.centerPc) : 0.0f);
        if (snapNow) v.dia = v.diaT;
        for (auto& s : v.slots)
        {
            if (s.gT <= 0.0f) continue;   // fading out: keeps gliding to where it was going
            const int off2 = s.off + shift(v.note + s.off, m) - dn;
            s.diaT = 100.0f * (float)(off2 - s.off) + (just ? nebula::Harmony::justDev(off2) - nebula::Harmony::justDev(s.off) : 0.0f);
        }
    }

private:
    // The implied 7-note scale of the progression (Scale Free = major, a 5-note scale = natural minor) and the
    // fold: a degree whose root lies above the tritone moves down instead (-5 .. +6 semitones).
    void scale(const MusicContext& m)
    {
        uint16_t mask = m.scaleMask;
        int n = 0; for (int k = 0; k < 12; ++k) n += (mask >> k) & 1;
        if (n != 7) mask = n == 0 ? (uint16_t)0x0AB5 : (uint16_t)0x05AD;   // major / natural minor
        int c = 0;
        for (int k = 0; k < 12 && c < 7; ++k) if ((mask >> k) & 1) pcs_[c++] = k;
        for (int k = 0, i = 0; k < 12; ++k) { if (i + 1 < 7 && pcs_[i + 1] <= k) ++i; idx_[k] = i; }
        fold_ = pcs_[deg_ % 7] > 6 ? -12 : 0;
    }

    double pos_ = 0.0;           // the free clock (chords)
    int64_t step_ = -1;          // the step playing (-1 = none)
    float cents_ = 0.0f, t_ = 0.0f;
    float lay_ = 0.0f, layT_ = 0.0f;
    bool dia_ = false;
    // The step's degree in the implied scale (pcs_: its pitch classes; idx_: the scale note at or below each pitch
    // class), the parallel shift in semitones and the fold (-12 when the degree's root lies above the tritone).
    int deg_ = 0, semis_ = 0, fold_ = 0;
    int pcs_[7] = {0, 2, 4, 5, 7, 9, 11}, idx_[12] = {};
};
