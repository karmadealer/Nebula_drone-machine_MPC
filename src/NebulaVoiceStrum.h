// VoiceStrum: Strum and the Arp (Arp Pattern, Ratchet, Arp Chance, Accent, Human), a support class of the voice
// synthesis, owned by the VoiceEngine.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Once per chunk, before the chord-tone gains (tick()): the Strum Amt glide, the step clock (the song position while
// the MPC plays, else free at the tempo), and on a new step the next chord tone of every sounding voice restarts its
// envelope (Strum Mode Up / Down / Up-Down / Random, or an Arp Pattern); then every envelope decays (Strum Ring) and
// is smoothed (5 ms). The Arp upgrades: Arp Chance skips a step, Human delays it (up to 30 ms, a quarter of a step at
// most) and varies its level, Accent makes the first step of a beat (of a bar for steps of a beat or longer) louder,
// Ratchet repeats the step's tone 2x / 3x inside the step (each a little softer). Idle (Strum 0 and faded out): returns
// at once and the chord-tone gains are left as they were. amt() = the glided Strum Amt the chord-tone gains use.
#pragma once

#include "NebulaTypes.h"
#include "NebulaRhythm.h"    // Rhythm::rnd
#include "NebulaStars.h"     // Stars::seed
#include "NebulaSources.h"   // hash
#include "dsp/math.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

class VoiceStrum
{
public:
    static constexpr int kChunk = NebulaGrid::kChunk;
    static constexpr int kSlots = 6;   // chord-tone slots per voice (= VoiceEngine::kSlots)

    // A new start: no step waiting, no ratchet, no chord tone stepped last.
    template <class Voices>
    void reset(Voices& vox) { due_ = -1; ratN_ = ratDone_ = 1; for (auto& v : vox) v.strumLast = -1; }

    float amt() const { return amt_; }

    // human = Rhythm Human (0..1), varSeed = the evolution's variation seed (the Arp's random decisions).
    template <class Voices>
    void tick(Voices& vox, const VoiceControls& vc, const VoiceClock& k, float human, uint32_t varSeed, float sr)
    {
        using mpc::dsp::clamp;
        if (amt_ == 0.0f && vc.strumAmtT == 0.0f) { step_ = -1; return; }
        const float glide = (float)kChunk / (0.020f * sr);
        if (amt_ < vc.strumAmtT) amt_ = std::min(vc.strumAmtT, amt_ + glide);
        else if (amt_ > vc.strumAmtT) amt_ = std::max(vc.strumAmtT, amt_ - glide);
        const double pps = k.ppqPerSample > 0.0 ? k.ppqPerSample : 2.0 / (double)sr;
        if (k.song)
            ph_ = (k.blockPpq + (double)(k.clock - k.blockClock) * pps) / vc.strumBeats;
        else
            ph_ += (double)kChunk * pps / vc.strumBeats;
        const int64_t step = (int64_t)std::floor(ph_);
        const bool fire = step != step_;
        step_ = step;
        const float stepSmp = (float)(vc.strumBeats / pps);
        // Ring: the envelope falls 60 dB in Strum Ring x one step.
        const float dec = std::exp(-6.9078f * (float)kChunk / std::max(1.0f, vc.strumRing * stepSmp));
        const float att = 1.0f - std::exp(-(float)kChunk / (0.005f * sr));
        if (vc.arpExt)
        {
            // The Arp upgrades (see the top of the file).
            if (fire)
            {
                const uint32_t sd = nebula::Stars::seed(varSeed) ^ 0x41525050u;   // "ARPP"
                const float sSec = stepSmp / sr;
                due_ = step; ratN_ = 1; ratDone_ = 0;
                dueAt_ = human > 0.0f ? human * std::min(0.25f, 0.03f / std::max(sSec, 1.0e-3f)) * nebula::Rhythm::rnd(sd, 2, step) : 0.0f;
                if (vc.arpChance < 1.0f && nebula::Rhythm::rnd(sd, 0, step) >= vc.arpChance) due_ = -1;
                else
                {
                    if (vc.ratchet > 0.0f && nebula::Rhythm::rnd(sd, 3, step) < vc.ratchet)
                        ratN_ = (vc.ratchet > 0.5f && nebula::Rhythm::rnd(sd, 4, step) < 2.0f * (vc.ratchet - 0.5f)) ? 3 : 2;
                    float lvl = 1.0f;
                    if (vc.accent > 0.0f)
                    {
                        const double unit = vc.strumBeats < 0.999 ? 1.0 : (k.beatsPerBar > 0.0 ? k.beatsPerBar : 4.0);
                        const double at = (double)step * vc.strumBeats;
                        const double r = at - std::floor(at / unit) * unit;
                        if (r > 0.5 * vc.strumBeats && unit - r > 0.5 * vc.strumBeats) lvl = 1.0f - 0.6f * vc.accent;
                    }
                    if (human > 0.0f) lvl *= 1.0f - 0.35f * human * nebula::Rhythm::rnd(sd, 1, step);
                    ratLvl_ = lvl;
                }
            }
            const float frac = (float)(ph_ - (double)step);
            int hit = 0;   // 1 = the step's tone, 2 = a ratchet repeat
            float hitLvl = 1.0f;
            if (due_ == step && ratDone_ < ratN_)
            {
                const float at = ratDone_ == 0 ? dueAt_ : std::max(dueAt_, (float)ratDone_ / (float)ratN_);
                if (frac >= at) { hit = ratDone_ == 0 ? 1 : 2; hitLvl = ratDone_ == 0 ? ratLvl_ : ratLvl_ * 0.8f; ++ratDone_; }
            }
            for (auto& v : vox)
            {
                if (!v.env.isActive()) continue;
                if (hit != 0)
                {
                    int idx[kSlots]; int n = 0;
                    for (int k = 0; k < kSlots; ++k)
                        if (v.slots[k].gT > 0.0f)
                        {
                            int j = n++;
                            while (j > 0 && v.slots[idx[j - 1]].off > v.slots[k].off) { idx[j] = idx[j - 1]; --j; }
                            idx[j] = k;
                        }
                    if (hit == 2 && v.strumLast >= 0 && v.slots[v.strumLast].gT > 0.0f) v.strumEnv[v.strumLast] = hitLvl;
                    else if (n > 0)
                    {
                        const int64_t s = step < 0 ? 0 : step;
                        int pos;
                        const int j = (int)(s % n);
                        switch (vc.arpPat)
                        {
                            case 1: pos = (j & 1) == 0 ? j / 2 : n - 1 - j / 2; break;                       // Converge
                            case 2: { const int c = n - 1 - j; pos = (c & 1) == 0 ? c / 2 : n - 1 - c / 2; break; }   // Diverge
                            case 3: { if (n < 2) { pos = 0; break; } const int t = (int)(s % (2 * n - 2)); pos = (t & 1) == 0 ? 0 : 1 + t / 2; break; }      // Thumb
                            case 4: { if (n < 2) { pos = 0; break; } const int t = (int)(s % (2 * n - 2)); pos = (t & 1) == 0 ? n - 1 : t / 2; break; }      // Pinky
                            case 5: { const int h = (n + 1) / 2; pos = j < h ? 2 * j : 2 * (j - h) + 1; break; }   // Skip
                            default:
                                if (vc.strumMode == 1) pos = n - 1 - j;
                                else if (vc.strumMode == 2 && n > 1) { const int p = (int)(s % (2 * n - 2)); pos = p < n ? p : 2 * n - 2 - p; }
                                else if (vc.strumMode == 3) pos = (int)(nebula::Sources::hash((uint32_t)s * 0x9E3779B9u + (uint32_t)v.note) % (uint32_t)n);
                                else pos = j;
                                break;
                        }
                        pos = clamp(pos, 0, n - 1);
                        v.strumEnv[idx[pos]] = hitLvl;
                        v.strumLast = idx[pos];
                    }
                }
                for (int k = 0; k < kSlots; ++k)
                {
                    v.strumLvl[k] += att * (v.strumEnv[k] - v.strumLvl[k]);
                    v.strumEnv[k] *= dec;
                }
            }
            return;
        }
        for (auto& v : vox)
        {
            if (!v.env.isActive()) continue;
            if (fire)
            {
                // Sounding chord tones, sorted by pitch (low to high).
                int idx[kSlots]; int n = 0;
                for (int k = 0; k < kSlots; ++k)
                    if (v.slots[k].gT > 0.0f)
                    {
                        int j = n++;
                        while (j > 0 && v.slots[idx[j - 1]].off > v.slots[k].off) { idx[j] = idx[j - 1]; --j; }
                        idx[j] = k;
                    }
                if (n > 0)
                {
                    int pos;
                    const int64_t s = step < 0 ? 0 : step;
                    if (vc.strumMode == 1) pos = n - 1 - (int)(s % n);
                    else if (vc.strumMode == 2 && n > 1) { const int p = (int)(s % (2 * n - 2)); pos = p < n ? p : 2 * n - 2 - p; }
                    else if (vc.strumMode == 3) pos = (int)(nebula::Sources::hash((uint32_t)s * 0x9E3779B9u + (uint32_t)v.note) % (uint32_t)n);
                    else pos = (int)(s % n);
                    v.strumEnv[idx[pos]] = 1.0f;
                }
            }
            for (int k = 0; k < kSlots; ++k)
            {
                v.strumLvl[k] += att * (v.strumEnv[k] - v.strumLvl[k]);
                v.strumEnv[k] *= dec;
            }
        }
    }

private:
    float amt_ = 0.0f;           // Strum Amt, glided (20 ms)
    double ph_ = 0.0;            // the step clock, in steps
    int64_t step_ = -1;          // the step under the chunk
    int64_t due_ = -1;           // a step waiting for its Human delay
    float dueAt_ = 0.0f;         // its delay (fraction of the step)
    int ratN_ = 1, ratDone_ = 1; // the current step's ratchet count and hits played
    float ratLvl_ = 1.0f;        // its level (Accent, Human)
};
