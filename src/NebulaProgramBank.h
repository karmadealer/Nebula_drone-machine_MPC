// Nebula - ProgramBank: the factory programs as the MPC lists them, built once from the tables of NebulaPrograms.h.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// A program sets the parameters before Quality (the MPC's own program values: selecting a program never changes
// the Quality of the instance) and, kept here and written by Nebula when a program is selected, the values of the
// stages added after Quality: Colour, Grain, Strings, Texture, Water, the late block and the tail (rhythm, Cosmos,
// extras). Every program starts from the parameters' defaults. Includes no engine: Nebula gives the defaults and
// the Texture slot of a file name.
#pragma once

#include <array>
#include <string>
#include <vector>
#include "NebulaPrograms.h"

class ProgramBank : private NebulaParamIds
{
public:
    using Colour = std::array<float, kNumColour>;
    using Grain = std::array<float, kNumGrain>;
    using Strings = std::array<float, kNumStr>;
    using Texture = std::array<float, kNumTex>;
    using WaterV = std::array<float, kNumWater>;

    // defaults: kNumParams plain values, the start of every program (read in its sections only: before Quality,
    // Colour, Grain, Strings, Texture, Water, late, tail). slotOf(file): the Texture slot playing that file.
    template <class SlotOf>
    void build(const float* defaults, SlotOf&& slotOf)
    {
        for (const nebprog::Program& p : nebprog::Factory::kPrograms) add(p, defaults, slotOf);
        order();
    }

    int size() const { return (int)names_.size(); }
    const std::vector<std::string>& names() const { return names_; }
    const std::vector<float>& values(int p) const { return vals_[(size_t)p]; }   // parameters 0 .. Quality - 1
    const Colour& colour(int p) const { return col_[(size_t)p]; }
    const Grain& grain(int p) const { return grain_[(size_t)p]; }
    const Strings& strings(int p) const { return str_[(size_t)p]; }
    const Texture& texture(int p) const { return tex_[(size_t)p]; }
    const WaterV& water(int p) const { return water_[(size_t)p]; }
    const std::vector<float>& late(int p) const { return late_[(size_t)p]; }    // kLateFirst .. kLiveFirst - 1
    const std::vector<float>& tail(int p) const { return tail_[(size_t)p]; }    // tailParam(0 .. kNumTail - 1)
    // The program number in the list of a program number stored before schema 38 (the definition order).
    const std::vector<int>& legacy() const { return legacy_; }

private:
    template <class SlotOf>
    void add(const nebprog::Program& prog, const float* defaults, SlotOf& slotOf);
    void order();

    std::vector<std::string> names_;
    std::vector<std::vector<float>> vals_;
    std::vector<Colour> col_;
    std::vector<Grain> grain_;
    std::vector<Strings> str_;
    std::vector<Texture> tex_;
    std::vector<WaterV> water_;
    std::vector<std::vector<float>> late_;
    std::vector<std::vector<float>> tail_;
    std::vector<int> legacy_;
};

template <class SlotOf>
inline void ProgramBank::add(const nebprog::Program& prog, const float* defaults, SlotOf& slotOf)
{
    using nebula::Move;
    const char* name = prog.name;
    std::vector<float> v((size_t)kQuality);
    for (int i = 0; i < kQuality; ++i) v[(size_t)i] = defaults[i];
    Colour col;
    for (int k = 0; k < kNumColour; ++k) col[(size_t)k] = defaults[kVowel + k];
    Grain grn;
    for (int k = 0; k < kNumGrain; ++k) grn[(size_t)k] = defaults[kGrainMix + k];
    Strings str;
    for (int k = 0; k < kNumStr; ++k) str[(size_t)k] = defaults[kStrMix + k];
    Texture tex;
    for (int k = 0; k < kNumTex; ++k) tex[(size_t)k] = defaults[kTexMix + k];
    WaterV wat;
    for (int k = 0; k < kNumWater; ++k) wat[(size_t)k] = defaults[kWaterOn + k];
    std::vector<float> late((size_t)kNumLate);
    for (int k = 0; k < kNumLate; ++k) late[(size_t)k] = defaults[kLateFirst + k];
    std::vector<float> rhy((size_t)kNumTail);
    for (int k = 0; k < kNumTail; ++k) rhy[(size_t)k] = defaults[tailParam(k)];
    // Express, the same in every factory program (a program may override them): press harder = brighter and
    // wetter; wheel up = more shimmer and width.
    v[(size_t)kPrsAmt1] = 35.0f;   // -> Cutoff
    v[(size_t)kPrsAmt2] = 25.0f;   // -> Rev Send
    v[(size_t)kWhlAmt1] = 50.0f;   // -> Shimmer
    v[(size_t)kWhlAmt2] = 30.0f;   // -> Width
    auto write = [&](const nebprog::Values& list)
    {
        for (const nebprog::Ov& o : list)
        {
            int id = o.id;
            float value = o.value;
            if (id == nebprog::kTexFile) { id = kTexSlot; value = (float)slotOf(nebprog::kTexFiles[(int)o.value]); }
            if (id < kQuality) v[(size_t)id] = value;
            else if (id >= kVowel && id < kVowel + kNumColour) col[(size_t)(id - kVowel)] = value;
            else if (id >= kGrainMix && id < kGrainMix + kNumGrain) grn[(size_t)(id - kGrainMix)] = value;
            else if (id >= kStrMix && id < kStrMix + kNumStr) str[(size_t)(id - kStrMix)] = value;
            else if (id >= kTexMix && id < kTexMix + kNumTex) tex[(size_t)(id - kTexMix)] = value;
            else if (id >= kWaterOn && id < kWaterOn + kNumWater) wat[(size_t)(id - kWaterOn)] = value;
            else if (id >= kLateFirst && id < kLiveFirst) late[(size_t)(id - kLateFirst)] = value;
            else if (isTail(id)) rhy[(size_t)tailIdx(id)] = value;
        }
    };
    if (prog.base) write(*prog.base);
    if (prog.scene) write(*prog.scene);
    write(prog.values);
    if (prog.after) write(*prog.after);
    // Every program plays its four macros (QUICK is a complete hub). A program that sets no macro route gets the
    // standard set, read from its own values; the macros start at 0, where a route changes nothing. Only stages
    // the program already runs are routed (a route to a stage that is off would open it and cost CPU).
    {
        bool any = false;
        for (int k = 0; k < 24; k += 2) any = any || late[(size_t)(kMac1DstA + k - kLateFirst)] != 0.0f;
        if (!any)
        {
            auto L = [&](int i) -> float& { return late[(size_t)(i - kLateFirst)]; };
            auto route = [&](int m, int r, int dst, float amt)
            { L(kMac1DstA + 6 * m + 2 * r) = (float)dst; L(kMac1DstA + 6 * m + 2 * r + 1) = amt; };
            // Macro 1 Tone: a dark program opens (Bright), a bright one closes (Dark).
            if (v[(size_t)kCutoff] > 4000.0f) route(0, 0, Move::kCutoff, -50.0f);
            else { route(0, 0, Move::kCutoff, 50.0f); route(0, 1, Move::kReso, 20.0f); }
            // Macro 2 Shine: more shimmer and a little more reverb.
            route(1, 0, Move::kShimmer, 60.0f); route(1, 1, Move::kRevSend, 25.0f);
            // Macro 3: towards oscillator 2 when it adds a different colour (Layer), else wider.
            const bool osc2Own = v[(size_t)kOsc2Level] >= 15.0f
                && (v[(size_t)kOsc2Wave] != v[(size_t)kOsc1Wave] || v[(size_t)kOsc2Oct] != 0.0f || v[(size_t)kOsc2Semi] != 0.0f);
            if (osc2Own) { route(2, 0, Move::kLayer, 40.0f); route(2, 1, Move::kDetune, 30.0f); }
            else { route(2, 0, Move::kWidth, 60.0f); route(2, 1, Move::kDetune, 40.0f); }
            // Macro 4: the program's own stage, else Echo (more delay feedback) or Reverb.
            if (wat[0] >= 0.5f) route(3, 0, Move::kWaterLvl, 100.0f);
            else if (tex[0] > 0.0f) { route(3, 0, Move::kTexScan, 60.0f); route(3, 1, Move::kTexMix, 30.0f); }
            else if (grn[0] > 0.0f) { route(3, 0, Move::kGrainDens, 50.0f); route(3, 1, Move::kGrainSpray, 40.0f); }
            else if (str[0] > 0.0f) { route(3, 0, Move::kStrBright, 50.0f); route(3, 1, Move::kStrDecay, 40.0f); }
            else if (L(kPulseAmt) > 0.0f) route(3, 0, Move::kPulse, 40.0f);
            else if (L(kStrumAmt) > 0.0f) route(3, 0, Move::kStrum, 40.0f);
            else if (col[(size_t)(kFmtMix - kVowel)] > 0.0f)   // towards the far end of the vowels
                route(3, 0, Move::kVowel, col[0] >= 50.0f ? -35.0f : 35.0f);
            else if (col[(size_t)(kResoMix - kVowel)] > 0.0f) route(3, 0, Move::kResoMix, 40.0f);
            else if (v[(size_t)kDlyMix] >= 8.0f) { route(3, 0, Move::kDlyFb, 60.0f); route(3, 1, Move::kRevSend, 20.0f); }
            else { route(3, 0, Move::kRevSend, 60.0f); route(3, 1, Move::kWidth, 30.0f); }
        }
    }
    // XY pad: every program decides what the pad moves, with routes in its last free mod slots (from slot 8 down,
    // up to four; a program with fewer free slots gets fewer). At rest (0 %) a route adds exactly 0, and none of
    // these destinations opens a stage.
    {
        int fs[4] = {-1, -1, -1, -1}, nf = 0;
        for (int m = Move::kSlots - 1; m >= 0 && nf < 4; --m)
            if (v[(size_t)(kM1Src + 3 * m)] == 0.0f && v[(size_t)(kM1Src + 3 * m + 1)] == 0.0f && v[(size_t)(kM1Src + 3 * m + 2)] == 0.0f)
                fs[nf++] = m;
        auto slot = [&](int m, int src, int dst, float amt)
        {
            if (m < 0) return;
            v[(size_t)(kM1Src + 3 * m)] = (float)src; v[(size_t)(kM1Src + 3 * m + 1)] = (float)dst;
            v[(size_t)(kM1Src + 3 * m + 2)] = amt;
        };
        const float m1Dst = late[(size_t)(kMac1DstA - kLateFirst)], m1Amt = late[(size_t)(kMac1DstA + 1 - kLateFirst)];
        // Per family (by name prefix) the pad plays what the family is about, always a stage the program already
        // runs; else the generic pair below: X the program's Black Hole (Macro 1 -> Horizon, the same amount),
        // else its brightness (Cutoff +40 %, -40 % for a bright program); Y space (Rev Send +50 %).
        int xd = 0, yd = Move::kRevSend;
        float xa = 0.0f, ya = 50.0f;
        {
            const std::string nm(name);
            const std::string fam = nm.substr(0, nm.find(' '));
            const float pulse = late[(size_t)(kPulseAmt - kLateFirst)], strum = late[(size_t)(kStrumAmt - kLateFirst)];
            const float fmt = col[(size_t)(kFmtMix - kVowel)], rso = col[(size_t)(kResoMix - kVowel)];
            const bool water = wat[0] >= 0.5f, grain = grn[0] > 0.0f, texOn = tex[0] > 0.0f, strings = str[0] > 0.0f;
            const bool cosOn = rhy[(size_t)tailIdx(kCosmosOn)] >= 0.5f;
            auto own = [&]()   // TOUR (and the stage rule): the program's own stage, like Macro 4
            {
                if (water) { xd = Move::kWaterLvl; xa = 60.0f; }
                else if (texOn) { xd = Move::kTexScan; xa = 60.0f; }
                else if (grain) { xd = Move::kGrainDens; xa = 50.0f; yd = Move::kGrainSpray; ya = 50.0f; }
                else if (strings) { xd = Move::kStrBright; xa = 50.0f; yd = Move::kStrDecay; ya = 40.0f; }
                else if (pulse > 0.0f) { xd = Move::kPulse; xa = 40.0f; }
                else if (strum > 0.0f) { xd = Move::kStrum; xa = 40.0f; }
                else if (cosOn) { xd = Move::kCosToneD; xa = 60.0f; }   // TOUR Cosmos Radio: the sky brightens
            };
            if (fam == "WTR" && water) { xd = Move::kWaterLvl; xa = 60.0f; }
            else if (fam == "GRN" && grain) { xd = Move::kGrainDens; xa = 50.0f; yd = Move::kGrainSpray; ya = 50.0f; }
            else if (fam == "TEX" && texOn) { xd = Move::kTexScan; xa = 60.0f; }
            else if (fam == "SYM" && strings) { xd = Move::kStrBright; xa = 50.0f; yd = Move::kStrDecay; ya = 40.0f; }
            else if (fam == "PLS" && pulse > 0.0f) { xd = Move::kPulse; xa = 40.0f; }
            else if (fam == "ARP" && strum > 0.0f) { xd = Move::kStrum; xa = 40.0f; }
            else if (fam == "SHM") { xd = Move::kShimmer; xa = 60.0f; }
            else if (fam == "COL" && fmt > 0.0f) { xd = Move::kVowel; xa = col[0] >= 50.0f ? -35.0f : 35.0f; }
            else if (fam == "COL" && rso > 0.0f) { xd = Move::kResoMix; xa = 40.0f; }
            else if (fam == "FLT") { yd = Move::kReso; ya = 30.0f; }
            else if (fam == "MOV") { yd = Move::kWidth; ya = 60.0f; }
            else if (fam == "TOUR" || fam == "ORB") own();   // 1.81 ORB: its own stage too
            // CSM: X plays the sky. More events: the chirps where they lead (the strongest Cosmos layer at 50 % or
            // more: Mag Chor +50 %), else the whistlers (Whistler +50 %: they come about twice as often or more).
            // Where a noise layer leads (hiss, static) X brightens the sky instead (Cos Tone +60 %): on noise the
            // tone is what the ear follows, and a level near its top has no room left. Y stays space (Rev Send).
            else if (fam == "CSM" && cosOn)
            {
                static const int kLay[5] = {kWhistlers, kMagChorus, kPulsar, kCosHiss, kCosStatic};
                int lead = -1;
                float best = 0.0f;
                for (int l = 0; l < 5; ++l)
                {
                    const float x = rhy[(size_t)tailIdx(kLay[l])];
                    if (x >= 50.0f && x > best) { best = x; lead = l; }
                }
                if (lead == 1) { xd = Move::kChorusD; xa = 50.0f; }
                else if (lead >= 3) { xd = Move::kCosToneD; xa = 60.0f; }
                else { xd = Move::kWhisD; xa = 50.0f; }
            }
            // DST: X = the swell (Amp Atk as Macro 1, FEnv Atk, Amp Rel longer), Y = space (Rev Send, as Macro 2).
            // The lowest of the four slots holds Amp Atk, so XY X's value text says "Swell".
            if (fam == "DST" && fs[3] >= 0)
            {
                slot(fs[3], Move::kSrcXyX, Move::kAmpAtk, m1Amt);
                slot(fs[2], Move::kSrcXyX, Move::kFenvAtkD, 60.0f);
                slot(fs[1], Move::kSrcXyX, Move::kAmpRel, 50.0f);
                slot(fs[0], Move::kSrcXyY, Move::kRevSend, 50.0f);
                fs[0] = fs[1] = -1;   // done: the generic pair below writes nothing
            }
            // NOR: X = the swell, Macro 1's three routes exactly (Amp Atk, FEnv Atk, then Amp Rel, or Amp Sus on the
            // struck sounds), Y = the fall (Horizon, as Macro 4: the pitch sinks, the sound darkens).
            if (fam == "NOR" && fs[3] >= 0)
            {
                for (int r = 0; r < 3; ++r)
                    slot(fs[3 - r], Move::kSrcXyX, (int)late[(size_t)(kMac1DstA + 2 * r - kLateFirst)],
                         late[(size_t)(kMac1DstA + 2 * r + 1 - kLateFirst)]);
                // The sinking pads (Horizon above 0) fall by themselves: there Y is space (Rev Send, as DST).
                const bool sinks = late[(size_t)(kHorizon - kLateFirst)] > 0.0f;
                slot(fs[0], Move::kSrcXyY, sinks ? Move::kRevSend : Move::kHorizon, 50.0f);
                fs[0] = fs[1] = -1;
            }
        }
        if ((int)m1Dst == Move::kHorizon && m1Amt != 0.0f) slot(fs[0], Move::kSrcXyX, Move::kHorizon, m1Amt);
        else if (xd != 0) slot(fs[0], Move::kSrcXyX, xd, xa);
        else slot(fs[0], Move::kSrcXyX, Move::kCutoff, v[(size_t)kCutoff] > 4000.0f ? -40.0f : 40.0f);
        slot(fs[1], Move::kSrcXyY, yd, ya);
    }
    // Staged in definition order; order() puts them in the MPC's list order.
    col_.push_back(col);
    grain_.push_back(grn);
    str_.push_back(str);
    tex_.push_back(tex);
    water_.push_back(wat);
    late_.push_back(late);
    tail_.push_back(rhy);
    names_.push_back(name);
    vals_.push_back(v);
}

inline void ProgramBank::order()
{
    // order[new] = old (definition index). A program missing from kOrder keeps its place after the listed ones
    // (never dropped), so a new program can never vanish from the MPC's list.
    const int n = (int)names_.size();
    std::vector<int> order;
    std::vector<std::string> names;
    std::vector<char> used((size_t)n, 0);
    for (const nebprog::Order& o : nebprog::Factory::kOrder)
        for (int i = 0; i < n; ++i)
            if (!used[(size_t)i] && names_[(size_t)i] == o.from)
            {
                used[(size_t)i] = 1; order.push_back(i); names.push_back(o.to ? o.to : o.from);
                break;
            }
    for (int i = 0; i < n; ++i)
        if (!used[(size_t)i]) { order.push_back(i); names.push_back(names_[(size_t)i]); }
    legacy_.assign((size_t)n, 0);
    for (int k = 0; k < n; ++k) legacy_[(size_t)order[(size_t)k]] = k;
    auto permute = [&](auto& vec) { auto c = vec; for (int k = 0; k < n; ++k) vec[(size_t)k] = c[(size_t)order[(size_t)k]]; };
    permute(col_); permute(grain_); permute(str_); permute(tex_);
    permute(water_); permute(late_); permute(tail_); permute(vals_);
    names_ = names;
}
