// Nebula - SoundsPage: the SOUNDS page of the LiveEngine (NebulaLive.h). The factory programs by type of sound
// (NebulaSounds.h), twelve a page: Sound Type and Sound Page only browse, a Sound changes the program.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// The page shows the sound playing (the program chosen last) whatever it lists. A tapped sound is a request
// (takeRequest()) that the LiveEngine carries out on the audio thread, at the bar line with Quantize.
// The port is the LiveEngine's (see NebulaLive.h): whole(i), quiet(i, plain), setBusy(), setBedProgram(pr),
// requestDisplayUpdate(). Includes no engine (NebulaParamIds comes first, from NebulaParams.h).
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>
#include "dsp/math.h"
#include "NebulaSounds.h"

class SoundsPage : private NebulaParamIds
{
public:
    // The programs found by name (constructor).
    void init(const std::vector<std::string>& names);
    // The page shows this type (and the sound playing, when it is one of its). Any thread (quiet writes only).
    template <class P> void view(P& p, int type);
    // The page goes to program pr.
    template <class P> void sync(P& p, int pr);
    // 1.79: a loaded project plays program pr; the page stays on the type and page it was saved with.
    template <class P> void keep(P& p, int pr);
    // parameterChanged() of Sound Type / Sound Page / Sound (any thread).
    template <class P> void changed(P& p, int index, float plain);

    int shown() const { return cur_.load(std::memory_order_relaxed); }   // the program chosen last
    void setShown(int pr) { cur_.store(pr, std::memory_order_relaxed); }
    int type(int pr) const { return type_[(size_t)pr]; }                // its type (-1 = on no page)
    const char* label(int pr) const { return label_[(size_t)pr]; }      // its name on the page ("" = none)
    size_t size() const { return label_.size(); }
    int takeRequest() { return req_.exchange(0, std::memory_order_acq_rel); }   // a tapped program + 1 (0 = none)
    bool asked() const { return req_.load(std::memory_order_relaxed) != 0; }
    void clearRequest() { req_.store(0, std::memory_order_relaxed); }

private:
    int prog_[nebsounds::kTypes][nebsounds::kSndSlots] = {}, n_[nebsounds::kTypes] = {};
    std::vector<int> type_, slot_;     // per program: its type (-1 = on no page), its slot 1..36
    std::vector<const char*> label_;   // per program: its name on the page
    std::atomic<int> cur_{0}, req_{0};
};

inline void SoundsPage::init(const std::vector<std::string>& names)
{
    type_.assign(names.size(), -1);
    slot_.assign(names.size(), 0);
    label_.assign(names.size(), "");
    for (const nebsounds::Sound& s : nebsounds::kSounds)
        for (size_t p = 0; p < names.size(); ++p)
            if (names[p] == s.program && type_[p] < 0 && n_[s.type] < nebsounds::kSndSlots)
            {
                prog_[s.type][n_[s.type]++] = (int)p;
                type_[p] = s.type; slot_[p] = n_[s.type]; label_[p] = s.label;
                break;
            }
}

template <class P> inline void SoundsPage::view(P& p, int type)
{
    const size_t pr = (size_t)shown();
    const int slot = pr < type_.size() && type_[pr] == type ? slot_[pr] : 0;
    p.quiet(kSndType, (float)type);
    p.quiet(kSndPage, (float)(slot ? (slot - 1) / nebsounds::kPerPage : 0));
    p.quiet(kSound, (float)slot);
}

template <class P> inline void SoundsPage::sync(P& p, int pr)
{
    if (pr < 0 || pr >= (int)type_.size()) return;
    cur_.store(pr, std::memory_order_relaxed);
    view(p, type_[(size_t)pr] < 0 ? p.whole(kSndType) : type_[(size_t)pr]);
}

template <class P> inline void SoundsPage::keep(P& p, int pr)
{
    if (pr < 0 || pr >= (int)type_.size()) return;
    cur_.store(pr, std::memory_order_relaxed);
    const int type = mpc::dsp::clamp(p.whole(kSndType), 0, nebsounds::kTypes - 1), n = n_[type];
    p.quiet(kSndType, (float)type);
    p.quiet(kSndPage, (float)mpc::dsp::clamp(p.whole(kSndPage), 0, std::max(0, (n - 1) / nebsounds::kPerPage)));
    p.quiet(kSound, (float)(type_[(size_t)pr] == type ? slot_[(size_t)pr] : 0));
}

template <class P> inline void SoundsPage::changed(P& p, int index, float plain)
{
    const int v = (int)std::lround(plain), type = mpc::dsp::clamp(p.whole(kSndType), 0, nebsounds::kTypes - 1), n = n_[type];
    if (index == kSndType) view(p, type);
    else if (index == kSndPage) p.quiet(kSndPage, (float)mpc::dsp::clamp(v, 0, std::max(0, (n - 1) / nebsounds::kPerPage)));
    else if (v >= 1 && v <= n)
    {
        const int pr = prog_[type][v - 1];
        p.quiet(kSndPage, (float)((v - 1) / nebsounds::kPerPage));
        cur_.store(pr, std::memory_order_relaxed);
        if (p.setBusy()) p.setBedProgram(pr);   // SET AS BED is at work
        else req_.store(pr + 1, std::memory_order_release);
    }
    else   // a turn past either end: back to the sound playing
    {
        const int pr = shown();
        p.quiet(kSound, (float)(type_[(size_t)pr] == type ? slot_[(size_t)pr] : 0));
    }
    p.requestDisplayUpdate();
}
