// CpuGuard: the CPU Guard's timing (runtime only, never saved). After every block while it is on, the
// block's own process() time decides the thinning level; Nebula applies the level (a lower unison and
// fewer voices for new notes, its kGuardUni / kGuardVox tables) when it reads the parameters.
#pragma once

#include <algorithm>
#include <atomic>

class CpuGuard
{
public:
    static constexpr int kMax = 4;   // levels 0 (no cap) .. kMax

    // Unthinned, no setting (prepare()).
    void reset() { set_ = level_ = 0; shown_.store(0, std::memory_order_relaxed); }

    // Off and nothing thinned: process() runs without timing.
    bool idle(int setting) const { return setting == 0 && set_ == 0; }

    // The share of the block time it used is smoothed over ~0.25 s (restarted at each step, so it
    // measures the current level only); over the budget 0.5 s or more after the last step: one step
    // thinner (skipping a step that would cap nothing in this program: p.bites(level) says whether a
    // level caps anything); under half the budget for wait_ (4 s, doubled up to 64 s each time it had
    // to thin again within 10 s of a step back): one step back. A new setting starts unthinned.
    // Realtime-safe: a few floats per block, no allocation, no lock, no I/O.
    template <class P> void update(P& p, int setting, double seconds, int frames, float sr)
    {
        static const float kBudget[4] = {0.0f, 0.60f, 0.40f, 0.25f};
        if (setting != set_)
        {
            set_ = setting; level_ = 0; load_ = 0.0f;
            t_ = 0.0f; sinceDown_ = 1.0e9f; wait_ = 4.0f;
        }
        if (setting > 0 && frames > 0)
        {
            const float blockSec = (float)frames / sr;
            const float load = (float)(seconds * (double)scale_) / blockSec;
            // A new level starts a new average (the old level's load must not decide the next step).
            if (t_ == 0.0f) load_ = load;
            else load_ += std::min(1.0f, blockSec / 0.25f) * (load - load_);
            t_ += blockSec;
            sinceDown_ += blockSec;
            const float b = kBudget[setting];
            if (load_ > b && t_ >= 0.5f && level_ < kMax)
            {
                int lv = level_ + 1;
                while (lv < kMax && !p.bites(lv)) ++lv;
                if (p.bites(lv))
                {
                    if (sinceDown_ < 10.0f) wait_ = std::min(64.0f, 2.0f * wait_);
                    level_ = lv; t_ = 0.0f;
                }
            }
            else if (level_ > 0 && load_ < 0.5f * b && t_ >= wait_)
            {
                --level_; t_ = 0.0f; sinceDown_ = 0.0f;
            }
            else if (level_ == 0 && t_ >= 60.0f) wait_ = 4.0f;   // calm for a minute: forget the back-off
        }
        shown_.store(level_, std::memory_order_relaxed);
    }

    int level() const { return level_; }                 // the thinning level (audio thread)
    void follow(int level) { level_ = level; }           // DUO: the second engine thins with the first
    int setting() const { return set_; }                 // the setting the state belongs to
    int shown() const { return shown_.load(std::memory_order_relaxed); }   // the level, for the value text (UI thread)
    void setScale(float s) { scale_ = s; }               // tests only: scales the measured time (a slower CPU)

private:
    int set_ = 0, level_ = 0;                // setting the state belongs to, thinning step
    float load_ = 0.0f;                      // smoothed share of the block time used (1 = all of it)
    float t_ = 0.0f, sinceDown_ = 1.0e9f, wait_ = 4.0f;   // seconds
    float scale_ = 1.0f;
    std::atomic<int> shown_{0};
};
