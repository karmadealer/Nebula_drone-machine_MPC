// Nebula 1.40 - Looper / resampler: records N bars of the synth bus and plays them back with
// varispeed and reverse, into the bus before the Grain cloud (Loop Grain opens the cloud).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original code by KD for Nebula.
//
// Signal flow (Nebula::process, after Colour, before Grain):
//   bus --(record: the take, Loop Bars long)--> buffer (stereo, kMaxSec, allocated on first use: 1.51.1)
//   bus += buffer read at pos (linear interpolation) x Loop Level x gain glide (20 ms)
//
// 1.43: the take is stored as 16-bit integers (int16, stereo interleaved) instead of 32-bit floats:
// 64 s in the memory 32 s took (about 11.3 MB at 44.1 kHz, 12.3 MB at 48 kHz). Scaling: +-4.0 (12 dB
// above full scale: the bus before the Master can exceed 1.0) maps to +-32767, so one step is
// 1.2e-4 and the rounding error is about -89 dB below full scale (RMS), under the hiss of tape, noise
// layer and reverb that the bus already carries; anything beyond +-4.0 is clipped (never reached by
// the factory programs). Rounded to nearest, without dither: dither would add a constant noise floor
// to every take (and to takes of takes, generation after generation) and would turn recorded digital
// silence into hiss; plain rounding keeps silence silent and its error is correlated with the signal
// only on tails below about -70 dBFS, where the reverb already masks it.
// 1.51.1: the take buffer costs memory only in instances that use the looper. 1.40-1.51.0 allocated
// it in prepare() for every instance (about 11 MB each, Loop on or not). Screen and Q-Link parameter
// writes arrive on the audio thread (docs/host-contract.md, Threads), so it is still never allocated
// there: a press of LOOP REC / Loop On (parameterChanged()) or Loop On in process() only raises a
// request flag (an atomic store, no lock); the looper's own worker thread (one per instance, created
// with the instance, 128 KB stack, asleep on a condition variable it re-checks every 10 ms) allocates
// the buffer, writes zeros into all of it (so every page is touched on the worker: the first take
// never page-faults on the audio thread) and publishes it through an atomic pointer. Until it is
// there the looper stays silent and the Loop status reads "Loading" (1.52.1; "Load" before) (about 10-40 ms on an MPC: up to one
// 10 ms poll + the 11 MB fill); a press or a first take waiting for it starts as soon as it is there.
// A project or a prepare() with Loop On allocates at once (prepare(): as before; a state load:
// requested while the parameters are written), so a loaded project is ready as before. The buffer is
// freed only in prepare() when the rate changes and at destruction, both with processing stopped.
// If the memory is not there the status reads "No RAM" and the looper stays off; the next press
// retries. If the worker thread cannot be created, prepare() allocates as in 1.51.0.
// States: Empty -> (LOOP REC, or Loop On with nothing recorded) Wait (until the next bar while the
// MPC plays, else at once) -> Rec (length + 10 ms) -> the last 10 ms are crossfaded into the start
// (a seamless seam) -> Play (Loop On) or Stop (Loop Off, the take kept). While a take records the
// old one does not play (the buffer is rewritten); the take holds everything on the bus at that
// point: drone, stars, water and the previous loop (resampling: what you heard before Rec).
// Varispeed: Loop Speed 25 .. 200 % (tape-like: the pitch moves with it), glided per sample; Loop
// Rev plays backwards. No allocation, locks or I/O in process(); idle = skipped entirely.
#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <new>
#if defined(_WIN32)
#include <thread>
#else
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#endif

namespace nebula {

class Looper
{
public:
    enum State { kEmpty = 0, kWait, kRec, kPlay, kStop };
    static constexpr float kMaxSec = 64.0f;          // longest take (1.43: 16 bars down to 60 BPM in 4/4; 1.40: 32 s)
    static constexpr float kToI = 32767.0f / 4.0f;   // 1.43 int16 storage: +-4.0 = +-32767
    static constexpr float kToF = 4.0f / 32767.0f;
    static constexpr float kXfadeSec = 0.010f;

    // worker false: no thread, never a take buffer. 1.74: job = other slow work for the same thread
    // (DUO makes its second engine there), asked for with requestJob() (any thread, lock-free).
    explicit Looper(bool worker = true, void (*job)(void*) = nullptr, void* arg = nullptr) : on1_(worker), job_(job), jobArg_(arg)
    {
        if (worker) startWorker();
    }
    static void yield()   // a thread that waits for the audio thread (never the audio thread)
    {
#if defined(_WIN32)
        std::this_thread::yield();
#else
        sched_yield();
#endif
    }
    void requestJob() { jobWant_.store(true, std::memory_order_release); }
    ~Looper()
    {
        stopWorker();
        delete[] buf_.load(std::memory_order_relaxed);
    }
    void stopWorker()
    {
        if (!thOk_) return;
        { std::lock_guard<std::mutex> lk(m_); quit_ = true; }
        cv_.notify_all();
#if defined(_WIN32)
        if (th_.joinable()) th_.join();
#else
        pthread_join(th_, nullptr);
#endif
        thOk_ = false;
    }
    Looper(const Looper&) = delete;
    Looper& operator=(const Looper&) = delete;

    // UI / prepare thread, processing stopped. now = the looper is in use (Loop On): allocate here.
    void prepare(float sr, bool now)
    {
        std::lock_guard<std::mutex> lk(m_);   // the worker allocates under the same lock
        const int frames = (int)(kMaxSec * sr) + 1;
        if (frames != frames_)
        {
            delete[] buf_.exchange(nullptr, std::memory_order_acq_rel);   // another rate: another size
            want_.store(false, std::memory_order_relaxed);                 // asked for again when used
            frames_ = frames;
        }
        sr_ = sr;
        xf_ = std::max(16, (int)(kXfadeSec * sr));
        gainStep_ = 1.0f / (0.020f * sr);
        failed_.store(false, std::memory_order_relaxed);
        if (on1_ && (now || !thOk_)) { want_.store(true, std::memory_order_relaxed); allocLocked(); }
        reset();
    }
    // Any thread, lock-free: ask the worker for the buffer (nothing when it is there or asked for).
    void request()
    {
        if (!want_.load(std::memory_order_relaxed)) want_.store(true, std::memory_order_release);
    }
    // A new press after "No RAM": try again.
    void retry() { if (failed_.load(std::memory_order_relaxed)) failed_.store(false, std::memory_order_release); }
    bool ready() const { return buf_.load(std::memory_order_acquire) != nullptr; }
    bool failed() const { return failed_.load(std::memory_order_relaxed); }
    bool loading() const { return want_.load(std::memory_order_relaxed) && !ready() && !failed(); }
    size_t bytes() const { return ready() ? (size_t)frames_ * 2 * sizeof(int16_t) : 0; }

    void reset() { state_ = kEmpty; len_ = pend_ = old_ = 0; pos_ = 0.0; recPos_ = 0; gain_ = 0.0f; spd_ = 1.0; }

    // Per block: settings. on = Loop switch, level 0..1, speed 0.25..2, rev.
    void set(bool on, float level, float speed, bool rev)
    {
        on_ = on; level_ = level; spdT_ = (double)speed * (rev ? -1.0 : 1.0);
        if (!on && state_ == kPlay) state_ = kStop;
        if (on && state_ == kStop) { state_ = kPlay; }
    }
    // A new take: wait for the bar (barIn = samples to the next bar start, < 0 = start now).
    void arm(int lenFrames, int barIn)
    {
        if (!ready()) return;   // 1.51.1: the caller waits for the buffer (Nebula::process)
        pend_ = std::max(64, std::min(lenFrames, frames_ - xf_ - 1));   // applied when Rec starts
        wait_ = barIn < 0 ? 0 : barIn;
        recPos_ = 0;
        state_ = kWait;
    }
    State state() const { return state_; }
    bool hasTake() const { return state_ == kPlay || state_ == kStop; }
    bool needsRun() const { return state_ == kWait || state_ == kRec || state_ == kPlay || gain_ > 0.0f; }
    int length() const { return len_; }

    // L/R in place (the bus).
    void process(float* L, float* R, int n)
    {
        int16_t* const buf = buf_.load(std::memory_order_acquire);
        if (buf == nullptr) return;   // never armed without it; idle
        for (int i = 0; i < n; ++i)
        {
            if (state_ == kWait)
            {
                if (wait_ > 0) --wait_;
                if (wait_ == 0) { state_ = kRec; recPos_ = 0; old_ = len_; len_ = pend_; }
            }
            if (state_ == kRec)
            {
                buf[(size_t)recPos_ * 2] = q(L[i]);
                buf[(size_t)recPos_ * 2 + 1] = q(R[i]);
                if (++recPos_ >= len_ + xf_) finishTake(buf);
            }
            // Playback gain: up while playing, down otherwise (a take that records fades out first).
            const float gT = state_ == kPlay ? level_ : 0.0f;
            if (gain_ != gT) gain_ = gain_ < gT ? std::min(gT, gain_ + gainStep_) : std::max(gT, gain_ - gainStep_);
            if (gain_ > 0.0f && len_ > 0)
            {
                // While a new take starts the old one fades out (20 ms) at its own length.
                const int ln = state_ == kRec && old_ > 0 ? old_ : len_;
                if (pos_ >= (double)ln) pos_ = std::fmod(pos_, (double)ln);
                spd_ += 0.0005 * (spdT_ - spd_);
                const int i0 = (int)pos_;
                const float f = (float)(pos_ - (double)i0);
                const int i1 = i0 + 1 >= ln ? 0 : i0 + 1;
                const int16_t* a = &buf[(size_t)i0 * 2];
                const int16_t* b = &buf[(size_t)i1 * 2];
                const float g = gain_ * kToF;
                const float aL = (float)a[0], aR = (float)a[1];
                L[i] += g * (aL + f * ((float)b[0] - aL));
                R[i] += g * (aR + f * ((float)b[1] - aR));
                pos_ += spd_;
                if (pos_ >= (double)ln) pos_ -= (double)ln;
                if (pos_ < 0.0) pos_ += (double)ln;
                if (pos_ < 0.0 || pos_ >= (double)ln) pos_ = 0.0;
            }
        }
    }

private:
    // The recording ran xf_ samples past the loop: fold them into its start (equal-gain linear
    // crossfade), so the end flows into the start without a click.
    void finishTake(int16_t* buf)
    {
        for (int k = 0; k < xf_; ++k)
        {
            const float w = (float)(k + 1) / (float)(xf_ + 1);   // 0 .. 1 over the fade
            for (int c = 0; c < 2; ++c)
            {
                int16_t& head = buf[(size_t)k * 2 + c];
                const float tail = (float)buf[(size_t)(len_ + k) * 2 + c];
                head = qi(tail * (1.0f - w) + (float)head * w);
            }
        }
        pos_ = spdT_ < 0.0 ? (double)(len_ - 1) : 0.0; spd_ = spdT_; old_ = 0;
        state_ = on_ ? kPlay : kStop;
    }

    // 1.43: float -> int16 (round to nearest, clipped at +-4.0) and an int16-scaled float -> int16.
    static int16_t qi(float v)
    {
        v = std::min(32767.0f, std::max(-32767.0f, v));
        return (int16_t)(v >= 0.0f ? (int)(v + 0.5f) : -(int)(0.5f - v));
    }
    static int16_t q(float x) { return qi(x * kToI); }

    // 1.51.1 worker: allocates the buffer on request (m_ held; prepare() takes it too).
    void allocLocked()
    {
        if (buf_.load(std::memory_order_relaxed) != nullptr || frames_ <= 0) return;
        const size_t n = (size_t)frames_ * 2;
        int16_t* p = new (std::nothrow) int16_t[n];
        if (p == nullptr) { failed_.store(true, std::memory_order_release); return; }
        std::memset(p, 0, n * sizeof(int16_t));   // touches every page here, not on the audio thread
        buf_.store(p, std::memory_order_release);
    }
    void run()
    {
        std::unique_lock<std::mutex> lk(m_);
        while (!quit_)
        {
            if (want_.load(std::memory_order_acquire) && !failed_.load(std::memory_order_acquire)) allocLocked();
            if (jobWant_.exchange(false, std::memory_order_acq_rel) && job_ != nullptr)
            {
                lk.unlock();   // prepare() must not wait for it here
                const bool ran = runJob();
                lk.lock();
                if (ran) continue;
                jobWant_.store(true, std::memory_order_release);   // 1.82.1: no thread now: again after the wait
            }
            cv_.wait_for(lk, std::chrono::milliseconds(10));
        }
    }
    // This thread's stack is small: the job gets a short-lived thread with 2 MB (given back when it ends).
    // False: there was no memory for that thread, the job has not run.
    bool runJob()
    {
#if defined(_WIN32)
        job_(jobArg_);
        return true;
#else
        pthread_attr_t at;
        pthread_t t;
        if (pthread_attr_init(&at) != 0) return false;
        pthread_attr_setstacksize(&at, 2 * 1024 * 1024);
        const bool ok = pthread_create(&t, &at, [](void* s) -> void* { Looper* l = static_cast<Looper*>(s); l->job_(l->jobArg_); return nullptr; }, this) == 0;
        if (ok) pthread_join(t, nullptr);
        pthread_attr_destroy(&at);
        return ok;
#endif
    }
    void startWorker()
    {
#if defined(_WIN32)
        try { th_ = std::thread([this] { run(); }); thOk_ = true; } catch (...) { thOk_ = false; }
#else
        pthread_attr_t at;
        if (pthread_attr_init(&at) != 0) return;
        size_t ss = 128 * 1024;   // small: the MPC locks process memory, a default 8 MB stack would cost RAM
        if (ss < (size_t)PTHREAD_STACK_MIN) ss = (size_t)PTHREAD_STACK_MIN;
        pthread_attr_setstacksize(&at, ss);
        thOk_ = pthread_create(&th_, &at, [](void* self) -> void* { static_cast<Looper*>(self)->run(); return nullptr; }, this) == 0;
        pthread_attr_destroy(&at);
#endif
    }

    std::atomic<int16_t*> buf_{nullptr};
    std::atomic<bool> want_{false}, failed_{false};
    std::mutex m_;
    std::condition_variable cv_;
    bool quit_ = false, thOk_ = false;
    const bool on1_;
    void (*const job_)(void*);
    void* const jobArg_;
    std::atomic<bool> jobWant_{false};
#if defined(_WIN32)
    std::thread th_;
#else
    pthread_t th_{};
#endif
    float sr_ = 44100.0f, level_ = 0.7f, gain_ = 0.0f, gainStep_ = 0.001f;
    int frames_ = 0, len_ = 0, pend_ = 0, old_ = 0, recPos_ = 0, wait_ = 0, xf_ = 441;
    double pos_ = 0.0, spd_ = 1.0, spdT_ = 1.0;
    bool on_ = false;
    State state_ = kEmpty;
};

} // namespace nebula
