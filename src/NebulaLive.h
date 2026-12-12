// Nebula - LiveEngine: the live performance. Scenes, Journey, the set list and the SOUNDS page (seamless program
// changes), bar Quantize, the layer mutes, Init Layer, Swell In, FADE OUT, Safety, the MIDI pad notes and the knob
// CC map.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// A scene, a set-list favourite, a journey leg and a seamless program change all move the sound the same way, with
// one glide (LiveGlide, NebulaLiveGlide.h) written on the absolute 128-sample grid (Nebula runs the block in grid
// pieces while anything here moves, see moving()), so a glide sounds the same whatever the host's block size. Writes
// are "quiet" (the atomics, no parameterChanged()): the audio thread never starts a parameter run or a press. The
// SOUNDS page is a SoundsPage (NebulaLiveSounds.h).
//
// Off (every live parameter at its default): tick() reads a few parameters per block, nothing is written, no
// piece splitting, the output stage (outSample()) is skipped.
//
// The engine reads and writes the parameters live, through a port, not through the block's ParamSnapshot: tick()
// runs before the block's parameters are read (its glides write the values the block then reads), the parameter
// and text calls run on the UI thread, and it rereads values it has just written. What belongs to the rest of
// Nebula (the program number, MUTATE, COLLAPSE, the modulation examples, DUO's pairs and SET AS BED, the held
// notes, the MPC's redraw) it asks for through the port as well. The port (Nebula::LivePort) gives
//   parameters  float plain(i), int whole(i), bool on(i), float norm(i), bool isFloat(i), float def(i),
//               float normOf(i, plain), void quiet(i, plain), void store(i, norm), void set(i, plain),
//               void flip(i) (a pad toggle), void texChosen() (the Texture slot was written)
//   time        float sr(), uint64_t clock(), uint64_t now() (the sample of the event being handled)
//   programs    int program(), void setProgram(pr), int numPrograms(), float progNorm(pr, i),
//               const std::vector<std::string>& names(), float seamSec(), void keepKey(uint8_t* set) (DUO: the key stays)
//   instance    bool under() (the BED), bool engOnly() (a reset that leaves the shared output stage), bool ownsOutput(),
//               bool topFading(), bool anyVoice(), bool loading(), int padBase()
//   requests    void mutate(), void collapse(), void exDrop(), void exTick(), void exReset(), bool exPending(),
//               int takePair(), void pairGo(p, start), void pairCheck(), bool pairAsked(), void clearPair(),
//               bool setBusy(), void setBedProgram(pr), void releaseSolo(), void redraw(), void requestDisplayUpdate()
// Includes no engine (NebulaParamIds comes first, from NebulaParams.h).
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "dsp/math.h"
#include "NebulaLiveGlide.h"
#include "NebulaLiveSounds.h"
#include "NebulaSounds.h"
#include "NebulaStateCodec.h"
#include "NebulaTypes.h"

class LiveEngine : private NebulaParamIds
{
    template <typename T> static constexpr T clamp(T v, T lo, T hi) { return mpc::dsp::clamp(v, lo, hi); }
    static constexpr uint64_t kTick = (uint64_t)NebulaGrid::kFxTick;

public:
    static constexpr int kMutes = 7;   // Water, Stars, Grain, Strings, Texture, Cosmos, City

    // The host transport of a block (or piece), as the bar Quantize needs it.
    struct Transport
    {
        bool playing = false;    // valid, playing and the song position known
        bool timed = false;      // and the tempo known (> 1 BPM): the bar lines can be found
        double bpm = 120.0, ppq = 0.0, rate = 44100.0;
        int num = 4, den = 4;    // the time signature as the host gives it (<= 0: 4)
        int frames = 0;          // the block's length
    };

    // ---- set-up (constructor / prepare) ---------------------------------------------------------------------
    void init();
    void prepare(float sr);
    void soundInit(const std::vector<std::string>& names);

    // ---- audio thread ---------------------------------------------------------------------------------------
    // Start of every block / piece, before the parameters are read: requests, bar-quantized actions, the glide,
    // the journey, the mutes, the output stage's switches, the texts.
    template <class P> void tick(P& p, const Transport& t);
    // FADE OUT and Safety switched (the instance that owns the output stage).
    template <class P> void outTick(P& p);
    // Anything moving or waiting: the block runs in grid pieces.
    template <class P> bool moving(P& p) const;
    // A press acts at the next bar line (Quantize while the MPC plays). Any thread.
    template <class P> bool waits(P& p) const { return p.whole(kQuantize) != 0 && songPlaying_.load(std::memory_order_relaxed); }
    // Samples from the start of this piece to the next Quantize line (0 = act now).
    template <class P> int64_t barIn(P& p, const Transport& t) const;
    // reset(): fresh = an opened instance or a loaded project; else a program change (or a resume).
    template <class P> void reset(P& p, bool fresh);
    // A change to program pr, gliding over Seamless (0: at once), starting at grid sample `start`.
    template <class P> void progGo(P& p, int pr, uint64_t start);
    // MIDI: Pad Notes and CC Map (true = the event was theirs; it does not play).
    template <class P> bool pad(P& p, bool noteOn, bool noteOff, int note);
    template <class P> bool cc(P& p, bool isController, int controller, int value);
    // Swell In for a voice that starts (0 = the note's own attack).
    template <class P> float swellMs(P& p, bool newPhrase);
    // The output stage, per sample after the master gain (only while outRuns()), then after the block.
    void outSample(float& l, float& r);
    template <class P> void outEnd(P& p);

    // ---- any thread -----------------------------------------------------------------------------------------
    // parameterChanged() of a live parameter before the SOUNDS page (Scene, Set List, Init Layer).
    template <class P> void paramChanged(P& p, int index, float plain);
    // parameterChanged() of Sound Type / Sound Page / Sound: a type or a page only browses, a sound changes the program.
    template <class P> void soundChanged(P& p, int index, float plain);
    // A sound parameter written by hand (knob, Q-Link, MUTATE): the sound is no longer the scene.
    template <class P> void edited(P& p, int index);
    // The value texts of the live parameters (false = not one of them).
    template <class P> bool text(P& p, int index, float plain, std::string& out);
    // The SOUNDS page shows this type / goes to program pr (quiet writes only).
    template <class P> void soundView(P& p, int type);
    template <class P> void soundSync(P& p, int pr);

    // ---- extra state (v43): the eight scenes --------------------------------------------------------------
    void saveScenes(StateWriter& w) const;
    void clearScenes() { for (auto& h : scnHas_) h.store(false, std::memory_order_release); }
    // The scene block at data[z] (u8 1, u8 count, u16 parameters, the scenes); false = not there (z unchanged).
    template <class P, class OldDest>
    bool readScenes(P& p, const uint8_t* data, size_t size, size_t& z, uint32_t v, OldDest oldDest);

    // ---- what the rest of Nebula reads ---------------------------------------------------------------------
    float mute(int k) const { return muteG_[k]; }   // a layer's mute gain (1 = not muted)
    bool outRuns() const { return liveOut_; }       // FADE OUT or Safety runs: the output stage is on
    bool fading() const { return fdRun_; }
    bool faded() const { return fdDone_; }          // FADE OUT reached silence
    bool gliding() const { return glide_.active(); }
    bool journeyRuns() const { return jRun_; }
    bool shows() const { return dispMove_; }        // a glide or a journey: the texts count down
    int barShown() const { return barSnap_.load(std::memory_order_relaxed); }   // bits: MUTATE, COLLAPSE, Sound, Pair wait
    const uint8_t* progSet() const { return progSet_; }   // what a program change writes
    int soundShown() const { return sounds_.shown(); }
    int soundType(int pr) const { return sounds_.type(pr); }
    const char* soundLabel(int pr) const { return sounds_.label(pr); }

    // ---- what the rest of Nebula tells it --------------------------------------------------------------------
    void collapseLater() { colPend_ = true; }
    void askMutate() { mutReq_.store(true, std::memory_order_release); }
    void setSceneShown(int s) { sceneShown_.store(s, std::memory_order_relaxed); }
    void setSoundShown(int pr) { sounds_.setShown(pr); }
    void seeProgram(int pr) { liveProg_ = pr; }    // the program is pr already (DUO made the engine): no change to glide

private:
    static int muteParam(int k) { return k < 5 ? kMuteWater + k : (k == 5 ? kMuteCosmos : kMuteCity); }
    template <class P> void storeScene(P& p, int s);
    template <class P> void journeyStop(P& p, bool done);
    template <class P> void journeyStart(P& p, uint64_t gc);
    template <class P> void journeyNext(P& p, uint64_t gc);
    template <class P> void favGo(P& p, int f, uint64_t start);
    template <class P> void sceneGo(P& p, int s, uint64_t start);
    template <class P> void initLayer(P& p, int k);

    uint8_t scnSet_[kNumParams] = {};    // 1 = the sound: what a scene stores and a glide moves
    uint8_t progSet_[kNumParams] = {};   // 1 = also what a program change writes (set list, Seamless)
    std::atomic<float> scn_[8][kNumParams];   // the scenes (normalised); any thread
    std::atomic<bool> scnHas_[8];
    LiveGlide glide_;   // audio thread
    // Journey.
    bool jRun_ = false, jLast_ = false;
    int jSeq_[4] = {0, 1, 2, 3}, jN_ = 0, jPos_ = -1, jFrom_ = 0, jTo_ = 1;
    std::atomic<int> jState_{0}, jLeg_{0}, jSecs_{0};   // texts: 0 off, 1 running, 2 needs scenes, 3 done
    // Requests (UI thread / pads) and bar-quantized actions.
    std::atomic<int> sceneReq_{0}, favReq_{0}, sceneShown_{0}, sceneSnap_{0};
    std::atomic<bool> mutReq_{false}, songPlaying_{false};
    int pendScene_ = 0, pendFav_ = 0, pendSnd_ = 0, pendPair_ = 0, lastSetList_ = 0, liveProg_ = 0;
    bool pendMut_ = false, colPend_ = false, pendWait_ = false;
    bool dispMove_ = false;
    SoundsPage sounds_;
    // Seamless: the sound before a program change.
    float prevNorm_[kNumParams] = {};
    bool prevValid_ = false;
    // Mutes, Swell In, FADE OUT, Safety.
    float muteG_[kMutes] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    std::atomic<int> muteSnap_{0}, barSnap_{0}, initShown_{0};   // texts: mutes fading (bits), bar waits (bits), last Init Layer
    uint64_t muteClock_ = 0, swEnd_ = 0;
    bool muteMoving_ = false;
    bool fadeLast_ = false, fdRun_ = false, fdDone_ = false, safetyOn_ = false, liveOut_ = false;
    float fdU_ = 0.0f, fdRate_ = 0.0f;
    std::atomic<int> fadeSnap_{0}, sfSnap_{0};
    float sfEnv_ = 0.0f, sfRef_ = 1.0f, sfG_ = 1.0f;
    float sfEnvA_ = 0.01f, sfEnvR_ = 0.001f, sfRefUp_ = 1.0e-5f, sfRefDn_ = 1.0e-5f, sfGA_ = 0.002f, sfGR_ = 1.0e-5f;
    // MIDI: pad notes, knob CCs (soft takeover).
    int padBase_ = -1, ccBase_ = -1;
    bool ccLive_[8] = {};
    float ccLast_[8] = {-1, -1, -1, -1, -1, -1, -1, -1}, ccSent_[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
};

// ---- set-up --------------------------------------------------------------------------------------------------
inline void LiveEngine::init()
{
    for (int i = 0; i < kNumParams; ++i) { scnSet_[i] = 1; progSet_[i] = 0; }
    // Not the sound: the Hold system, the performance buttons, MUTATE and its settings, Morph,
    // Quality / Freeze Mode / CPU Guard, the looper, COLLAPSE, the live parameters themselves.
    for (int i : {(int)kHoldMode, (int)kHold, (int)kReleaseBtn, (int)kCapture, (int)kRecall, (int)kReEvolve,
                  (int)kFlyBtn, (int)kMutate, (int)kMutAmt, (int)kMutHarm, (int)kOutL, (int)kOutR,
                  (int)kMorphTgt, (int)kMorph, (int)kQuality, (int)kFreezeMode, (int)kMutBack, (int)kMutFwd,
                  (int)kLoopOn, (int)kLoopRec, (int)kCpuGuard, (int)kCollapse})
        scnSet_[i] = 0;
    for (int i = kLockOsc; i <= kLockMod; ++i) scnSet_[i] = 0;
    for (int i = kLiveFirst; i < kRhyFirst; ++i) scnSet_[i] = 0;   // the rhythm parameters after them are sound
    scnSet_[kMuteCosmos] = 0;   // a live mute (the Cosmos parameters before it are sound)
    scnSet_[kInitLayer] = 0;    // a live pad row (a tap, never a value of the sound)
    scnSet_[kMuteCity] = 0;     // a live mute (the City parameters before it are sound)
    for (int i = kSndType; i < kNumParams; ++i) scnSet_[i] = 0;   // the SOUNDS page (what it shows), DUO
    scnSet_[kMutDir] = 0;       // a MUTATE setting (like Mutate Amt)
    // What a program change writes (parameterChanged): its values before Quality, Colour, the Sync
    // parameters (to their defaults), Grain / Strings / Texture / Water, the late values.
    for (int i = 0; i < kQuality; ++i) progSet_[i] = 1;
    for (int k = 0; k < kNumColour; ++k) progSet_[kVowel + k] = 1;
    for (int i = kLfo1Sync; i <= kOrbDiv; ++i) progSet_[i] = 1;
    for (int k = 0; k < kNumGrain; ++k) progSet_[kGrainMix + k] = 1;
    for (int k = 0; k < kNumStr; ++k) progSet_[kStrMix + k] = 1;
    for (int k = 0; k < kNumTex; ++k) progSet_[kTexMix + k] = 1;
    for (int k = 0; k < kNumWater; ++k) progSet_[kWaterOn + k] = 1;
    for (int i = kLateFirst; i < kLiveFirst; ++i) progSet_[i] = 1;
    for (int i = kRhyFirst; i < kNumParams; ++i) progSet_[i] = 1;   // rhythm and after
    for (int i = 0; i < kNumParams; ++i) progSet_[i] &= scnSet_[i];
    glide_.init();
    for (int s = 0; s < 8; ++s)
    {
        scnHas_[s].store(false, std::memory_order_relaxed);
        for (int i = 0; i < kNumParams; ++i) scn_[s][i].store(0.0f, std::memory_order_relaxed);
    }
}

// Safety: level follower 5 ms / 300 ms, reference rise 6 s / fall 2 s, gain 10 ms / 1.5 s.
inline void LiveEngine::prepare(float sr)
{
    auto pole = [&](float s) { return 1.0f - std::exp(-1.0f / (s * sr)); };
    sfEnvA_ = pole(0.005f); sfEnvR_ = pole(0.3f); sfRefUp_ = pole(6.0f); sfRefDn_ = pole(2.0f);
    sfGA_ = pole(0.01f); sfGR_ = pole(1.5f);
}

inline void LiveEngine::soundInit(const std::vector<std::string>& names) { sounds_.init(names); }

// ---- helpers -----------------------------------------------------------------------------------------------
// Every parameter of the scene set as it is now, into scene s (0..7). Any thread.
template <class P> inline void LiveEngine::storeScene(P& p, int s)
{
    for (int i = 0; i < kNumParams; ++i) scn_[s][i].store(p.norm(i), std::memory_order_relaxed);
    scnHas_[s].store(true, std::memory_order_release);
}

// Samples from the start of this piece to the next Quantize line (0 = act now: Quantize Off, or the
// MPC is not playing, or the line is inside this piece).
template <class P> inline int64_t LiveEngine::barIn(P& p, const Transport& t) const
{
    const int q = clamp(p.whole(kQuantize), 0, 4);
    if (q == 0 || !t.timed) return 0;
    static const double kBars[4] = {1.0, 2.0, 4.0, 8.0};
    const int num = t.num > 0 ? t.num : 4;
    const int den = t.den > 0 ? t.den : 4;
    const double len = kBars[q - 1] * (double)num * 4.0 / (double)den;
    const double next = std::ceil(t.ppq / len - 1.0e-9) * len;
    const double pps = t.bpm / 60.0 / t.rate;
    const int64_t d = (int64_t)std::llround((next - t.ppq) / pps);
    return d < (int64_t)t.frames ? 0 : d;
}

template <class P> inline void LiveEngine::journeyStop(P& p, bool done)
{
    if (p.on(kJourney)) p.quiet(kJourney, 0.0f);
    jLast_ = false;
    if (jRun_ && glide_.active()) glide_.stop();   // the sound stays where it is
    jRun_ = false;
    jState_.store(done ? 3 : 0, std::memory_order_relaxed);
    p.redraw();
}

// Scenes 1..4 that are stored, in order; the journey needs two.
template <class P> inline void LiveEngine::journeyStart(P& p, uint64_t gc)
{
    jN_ = 0;
    for (int s = 0; s < 4; ++s) if (scnHas_[s].load(std::memory_order_acquire)) jSeq_[jN_++] = s;
    if (jN_ < 2) { jRun_ = false; jState_.store(2, std::memory_order_relaxed); p.redraw(); return; }
    jRun_ = true; jPos_ = -1;
    float to[kNumParams];
    for (int i = 0; i < kNumParams; ++i) to[i] = scn_[jSeq_[0]][i].load(std::memory_order_relaxed);
    glide_.start(p, to, scnSet_, p.plain(kSceneGlide), 1, gc);
    p.quiet(kScene, (float)(jSeq_[0] + 1));
    jState_.store(1, std::memory_order_relaxed);
    p.redraw();
}

// The glide of a leg ended: the next leg (or the end).
template <class P> inline void LiveEngine::journeyNext(P& p, uint64_t gc)
{
    ++jPos_;
    const bool loop = p.on(kJrnyLoop);
    if (jPos_ >= jN_ - 1 && !loop) { journeyStop(p, true); return; }
    if (jPos_ >= jN_) jPos_ = 0;
    const int from = jSeq_[jPos_], to = jSeq_[(jPos_ + 1) % jN_];
    if (!scnHas_[to].load(std::memory_order_acquire)) { journeyStop(p, false); return; }
    const float sec = clamp(p.plain(kLeg1Time + from), 1.0f, 20.0f) * 60.0f;
    const int crv = clamp(p.whole(kLeg1Curve + from), 0, 4);
    glide_.setHold(clamp(p.plain(kSceneGlide) / sec, 0.05f, 1.0f));
    float t[kNumParams];
    for (int i = 0; i < kNumParams; ++i) t[i] = scn_[to][i].load(std::memory_order_relaxed);
    glide_.start(p, t, scnSet_, sec, crv, gc);
    if (!glide_.active()) glide_.wait(gc, (double)sec * (double)p.sr());   // nothing differs: the leg still takes its time
    jFrom_ = from; jTo_ = to;
    p.quiet(kScene, (float)(from + 1));
    p.redraw();
}

// ---- SOUNDS page (any thread: quiet writes only) -------------------------------------------------------------
template <class P> inline void LiveEngine::soundView(P& p, int type) { sounds_.view(p, type); }
template <class P> inline void LiveEngine::soundSync(P& p, int pr) { sounds_.sync(p, pr); }

// A set-list favourite (1..8). Audio thread.
template <class P> inline void LiveEngine::favGo(P& p, int f, uint64_t start)
{
    const int pr = clamp(p.whole(kFav1 + f - 1), 0, p.numPrograms() - 1);
    progGo(p, pr, start);
    soundSync(p, pr);
}

// Change to program pr, gliding over Seamless (0: at once). Audio thread.
template <class P> inline void LiveEngine::progGo(P& p, int pr, uint64_t start)
{
    pr = clamp(pr, 0, p.numPrograms() - 1);
    float to[kNumParams];
    for (int i = 0; i < kNumParams; ++i) to[i] = progSet_[i] ? p.progNorm(pr, i) : 0.0f;
    if (jRun_) journeyStop(p, false);
    uint8_t set[kNumParams];
    std::memcpy(set, progSet_, sizeof set);
    p.keepKey(set);   // with DUO on the key stays
    glide_.start(p, to, set, p.seamSec(), 1, start);
    p.setProgram(pr); liveProg_ = pr;
    if (p.whole(kScene) != 0) p.quiet(kScene, 0.0f);
    p.redraw();
}

template <class P> inline void LiveEngine::sceneGo(P& p, int s, uint64_t start)
{
    if (s < 1 || s > 8 || !scnHas_[s - 1].load(std::memory_order_acquire)) return;
    float to[kNumParams];
    for (int i = 0; i < kNumParams; ++i) to[i] = scn_[s - 1][i].load(std::memory_order_relaxed);
    glide_.start(p, to, scnSet_, p.plain(kSceneGlide), 1, start);
    p.quiet(kScene, (float)s);
    p.redraw();
}

// ---- audio thread: start of every block / piece ----------------------------------------------------------------
template <class P> inline void LiveEngine::tick(P& p, const Transport& tr)
{
    const uint64_t clk = p.clock();
    const uint64_t gc = clk - clk % kTick;
    songPlaying_.store(tr.playing, std::memory_order_relaxed);
    {   // MIDI pads / knobs: their note / CC range (read once per block)
        static const int kCcBase[4] = {-1, 70, 20, 102};
        padBase_ = p.padBase();
        ccBase_ = kCcBase[clamp(p.whole(kCcMap), 0, 3)];
    }
    liveProg_ = p.program();

    // Requests from the UI thread / the pads: wait for the bar (Quantize), else act now.
    const int sReq = sceneReq_.exchange(0, std::memory_order_acq_rel);
    if (sReq > 0) { pendScene_ = sReq; if (jRun_) journeyStop(p, false); }
    const int fReq = favReq_.exchange(0, std::memory_order_acq_rel);
    if (fReq > 0) { pendFav_ = fReq; pendSnd_ = pendPair_ = 0; }
    const int nReq = sounds_.takeRequest();   // the last tap wins
    if (nReq > 0) { pendSnd_ = nReq; pendFav_ = 0; pendPair_ = 0; }
    const int pReq = p.under() ? 0 : p.takePair();
    if (pReq > 0) { pendPair_ = pReq; pendSnd_ = pendFav_ = 0; }
    else if (!p.under() && pendPair_ == 0) p.pairCheck();
    if (mutReq_.exchange(false, std::memory_order_acq_rel)) pendMut_ = true;
    if (pendScene_ || pendFav_ || pendSnd_ || pendPair_ || pendMut_ || colPend_)
    {
        const int64_t d = barIn(p, tr);
        pendWait_ = d > 0;
        if (d == 0)
        {
            if (pendFav_) { favGo(p, pendFav_, gc); pendFav_ = 0; }
            if (pendSnd_) { progGo(p, pendSnd_ - 1, gc); pendSnd_ = 0; }   // the page shows it since the tap
            if (pendPair_) { p.pairGo(pendPair_ - 1, gc); pendPair_ = 0; }
            if (pendScene_) { sceneGo(p, pendScene_, gc); pendScene_ = 0; }
            if (colPend_) { p.collapse(); colPend_ = false; }
            if (pendMut_)
            {
                pendMut_ = false;
                p.mutate();
            }
        }
    }
    else pendWait_ = false;

    // Journey: JOURNEY switched on / off; the next leg when one ends.
    {
        const bool jb = p.on(kJourney);
        if (jb != jLast_)
        {
            jLast_ = jb;
            if (jb) journeyStart(p, gc);
            else { jRun_ = false; if (glide_.active()) glide_.stop(); jState_.store(0, std::memory_order_relaxed); p.redraw(); }
        }
        else if (jb && !jRun_ && jState_.load(std::memory_order_relaxed) == 2) journeyStart(p, gc);   // waiting for scenes
    }
    if (glide_.active()) glide_.step(p, gc);
    p.exTick();
    if (jRun_ && !glide_.active()) journeyNext(p, gc);

    // Layer mutes: each gain moves to 0 / 1 in Mute Fade (on the grid clock).
    {
        float t[kMutes];
        bool need = false;
        for (int k = 0; k < kMutes; ++k) { t[k] = p.on(muteParam(k)) ? 0.0f : 1.0f; need = need || muteG_[k] != t[k]; }
        const double dt = (double)(gc - muteClock_);
        muteClock_ = gc;
        bool moving = false;
        if (need)
        {
            const float step = (float)(dt / ((double)clamp(p.plain(kMuteFade), 0.1f, 10.0f) * (double)p.sr()));
            for (int k = 0; k < kMutes; ++k)
            {
                float& g = muteG_[k];
                if (g < t[k]) g = std::min(t[k], g + step);
                else if (g > t[k]) g = std::max(t[k], g - step);
                moving = moving || g != t[k];
            }
        }
        muteMoving_ = moving;
        // Which mutes are fading (their pad texts); a change asks the MPC to redraw.
        int ms = 0;
        for (int k = 0; k < kMutes; ++k) if (muteG_[k] != t[k]) ms |= 1 << k;
        if (ms != muteSnap_.load(std::memory_order_relaxed)) { muteSnap_.store(ms, std::memory_order_relaxed); p.redraw(); }
    }

    if (p.ownsOutput()) outTick(p);   // with DUO, Nebula's duoPiece() does it
    // Seamless: what the sound was, for a program change (reset() glides from it).
    if (p.norm(kSeamless) > 0.0f || p.under())   // the BED always glides
    {
        for (int i = 0; i < kNumParams; ++i) if (progSet_[i]) prevNorm_[i] = p.norm(i);
        prevValid_ = true;
    }
    else prevValid_ = false;

    // Value texts (UI thread): the knobs move with a glide, the texts count down.
    sceneSnap_.store((glide_.active() && !jRun_ ? 1000 + (int)(glide_.progress() * 100.0f) : 0) + (pendScene_ && pendWait_ ? 2000 : 0), std::memory_order_relaxed);
    {   // MUTATE / COLLAPSE / a sound / a pair waiting for the bar line (their texts say "Next bar")
        const int w = (pendWait_ && pendMut_ ? 1 : 0) | (pendWait_ && colPend_ ? 2 : 0) | (pendWait_ && pendSnd_ ? 4 : 0) | (pendWait_ && pendPair_ ? 8 : 0);
        if (w != barSnap_.load(std::memory_order_relaxed)) { barSnap_.store(w, std::memory_order_relaxed); p.redraw(); }
    }
    if (jRun_)
    {
        const double left = glide_.active() ? std::max(0.0, glide_.length() * (1.0 - (double)glide_.progress())) / (double)p.sr() : 0.0;
        jSecs_.store((int)std::ceil(left), std::memory_order_relaxed);
        jLeg_.store(jPos_ < 0 ? 100 + jSeq_[0] : (jFrom_ * 10 + jTo_), std::memory_order_relaxed);
    }
    dispMove_ = glide_.active() || jRun_;
}

// FADE OUT and Safety: the shared output stage (the outer instance). Start of every block / piece.
template <class P> inline void LiveEngine::outTick(P& p)
{
    // FADE OUT: switched on = fade to silence in Fade Time; off = back in max(Swell In, 2 s).
    {
        const bool fo = p.on(kFadeOut);
        if (fo != fadeLast_)
        {
            fadeLast_ = fo;
            const float sec = fo ? clamp(p.plain(kFadeTime), 5.0f, 120.0f) : std::max(2.0f, p.plain(kSwellIn));
            fdRate_ = (fo ? 1.0f : -1.0f) / (sec * p.sr());
            fdRun_ = fo || fdU_ > 0.0f;
            fdDone_ = false;
            p.redraw();
        }
    }
    // Safety: on / off (off: its state starts again when turned on).
    {
        const bool sf = p.on(kSafety);
        if (sf && !safetyOn_) { sfEnv_ = 0.0f; sfRef_ = 1.0f; sfG_ = 1.0f; }
        safetyOn_ = sf;
    }
    liveOut_ = fdRun_ || safetyOn_;
    if (fdRun_) fadeSnap_.store(fadeLast_ ? (fdU_ >= 1.0f ? -1 : (int)std::ceil((1.0f - fdU_) / (fdRate_ * p.sr())))
                                          : 10000 + (int)std::ceil(fdU_ / (-fdRate_ * p.sr())), std::memory_order_relaxed);
    else fadeSnap_.store(0, std::memory_order_relaxed);
}

template <class P> inline bool LiveEngine::moving(P& p) const
{
    return glide_.active() || jRun_ || muteMoving_ || (pendWait_ && (pendScene_ || pendFav_ || pendSnd_ || pendPair_ || pendMut_ || colPend_))
        || sceneReq_.load(std::memory_order_relaxed) != 0 || favReq_.load(std::memory_order_relaxed) != 0
        || sounds_.asked() || p.pairAsked()
        || p.exPending() || mutReq_.load(std::memory_order_relaxed);
}

// ---- reset() -------------------------------------------------------------------------------------------------
// fresh: an opened instance or a loaded project (no glide, no journey, never silent).
// Otherwise: a program change (or a resume): the journey stops; with Seamless the sound glides from
// what it was to the new program (tails and held notes went on anyway: a program change is no reset).
template <class P> inline void LiveEngine::reset(P& p, bool fresh)
{
    const uint64_t clk = p.clock();
    const uint64_t gc = clk - clk % kTick;
    lastSetList_ = p.whole(kSetList);
    if (fresh)
    {
        glide_.stop(); jRun_ = false; jLast_ = false;
        if (p.on(kJourney)) p.quiet(kJourney, 0.0f);
        if (p.on(kFadeOut) && !p.engOnly()) p.quiet(kFadeOut, 0.0f);
        if (p.on(kStore)) p.quiet(kStore, 0.0f);
        jState_.store(0, std::memory_order_relaxed);
        if (!p.engOnly()) { fadeLast_ = false; fdU_ = 0.0f; fdRun_ = false; fdDone_ = false; safetyOn_ = false; liveOut_ = false; }
        pendScene_ = pendFav_ = pendSnd_ = pendPair_ = 0; pendMut_ = colPend_ = pendWait_ = false;
        sceneReq_.store(0, std::memory_order_relaxed); favReq_.store(0, std::memory_order_relaxed);
        sounds_.clearRequest(); if (!p.engOnly()) p.clearPair();
        p.exReset();
        soundSync(p, p.program());   // the SOUNDS page opens on the project's program
        for (int k = 0; k < kMutes; ++k) muteG_[k] = p.on(muteParam(k)) ? 0.0f : 1.0f;
        muteClock_ = gc; muteMoving_ = false;
        swEnd_ = 0;
        prevValid_ = false;
        liveProg_ = p.program();
        p.redraw();
        return;
    }
    const bool progChanged = p.program() != liveProg_;
    bool differs = false;
    if (prevValid_)
        for (int i = 0; i < kNumParams && !differs; ++i) differs = progSet_[i] && prevNorm_[i] != p.norm(i);
    if (progChanged) { pendSnd_ = pendPair_ = 0; soundSync(p, p.program()); }   // the MPC's own list moves the SOUNDS page
    if (!progChanged && !differs) return;   // a resume: nothing changed
    liveProg_ = p.program();
    if (jRun_ || p.on(kJourney)) journeyStop(p, false);
    glide_.stop();
    if (p.whole(kScene) != 0) p.quiet(kScene, 0.0f);
    if (prevValid_ && differs)
    {
        float to[kNumParams];
        for (int i = 0; i < kNumParams; ++i)
        {
            to[i] = p.norm(i);
            if (progSet_[i]) p.store(i, prevNorm_[i]);
        }
        glide_.start(p, to, progSet_, p.seamSec(), 1, gc);
    }
    p.redraw();
}

// ---- parameterChanged() (any thread) ---------------------------------------------------------------------------
template <class P> inline void LiveEngine::paramChanged(P& p, int index, float plain)
{
    if (index == kScene)
    {
        const int s = (int)std::lround(plain);
        if (s < 1 || s > 8) return;
        if (p.on(kStore))
        {
            storeScene(p, s - 1);
            p.quiet(kStore, 0.0f);
            sceneShown_.store(s, std::memory_order_relaxed);   // the sound now is this scene
            p.requestDisplayUpdate();
            return;
        }
        if (!scnHas_[s - 1].load(std::memory_order_acquire))
        {   // an empty scene: nothing to glide to (the pad shows the scene that plays)
            p.quiet(kScene, (float)sceneShown_.load(std::memory_order_relaxed));
            p.requestDisplayUpdate();
            return;
        }
        sceneShown_.store(s, std::memory_order_relaxed);
        sceneReq_.store(s, std::memory_order_release);
        return;
    }
    if (index == kSetList)
    {
        const int f = (int)std::lround(plain);
        if (f >= 1 && f <= 8) favReq_.store(f, std::memory_order_release);
    }
    if (index == kInitLayer) initLayer(p, (int)std::lround(plain));
}

template <class P> inline void LiveEngine::soundChanged(P& p, int index, float plain) { sounds_.changed(p, index, plain); }

// Init Layer: a tap on a MIXER pad (UI thread) puts one layer's settings back to their defaults, as
// if turned by hand (set(): the MPC shows the new values, a scene that played is left). What stays: the
// layer's switch and level (it keeps playing, or stays off), its source (Texture), its mute; then the pad
// row goes back to None (the next tap on the same pad acts again) and its text says what was reset.
template <class P> inline void LiveEngine::initLayer(P& p, int k)
{
    if (k < 1 || k > 7) return;
    int a = 0, b = 0;            // the range [a, b) to reset
    int keep0 = -1, keep1 = -1;  // kept inside it
    switch (k)
    {
        case 1: a = kWaterOn; b = kWaterOn + kNumWater; keep0 = kWaterOn; keep1 = kWaterLvl; break;
        case 2: a = kStarOn; b = kStarWidth + 1; keep0 = kStarOn; keep1 = kStarOn + 1; break;   // CONSTELL, Star Level
        case 3: a = kGrainMix; b = kGrainMix + kNumGrain; keep0 = kGrainMix; break;
        case 4: a = kStrMix; b = kStrMix + kNumStr; keep0 = kStrMix; break;
        case 5: a = kTexMix; b = kTexMix + kNumTex; keep0 = kTexMix; keep1 = kTexSlot; break;
        case 6: a = kCosFirst; b = kTailEnd; keep0 = kCosmosOn; keep1 = kCosLvl; break;
        default: a = kCityOn; b = kCityWidth + 1; keep0 = kCityOn; keep1 = kCityLvl; break;
    }
    for (int i = a; i < b; ++i)
        if (i != keep0 && i != keep1 && p.plain(i) != p.def(i)) p.set(i, p.def(i));
    initShown_.store(k, std::memory_order_relaxed);
    p.quiet(kInitLayer, 0.0f);
    p.requestDisplayUpdate();
}

template <class P> inline void LiveEngine::edited(P& p, int index)
{
    if (!scnSet_[index] || p.whole(kScene) == 0 || p.loading()) return;
    p.quiet(kScene, 0.0f);
    sceneShown_.store(0, std::memory_order_relaxed);
    p.redraw();
}

// ---- MIDI (audio thread) ---------------------------------------------------------------------------------------
// Pad Notes: from the base note, 28 notes (MPK mini pads, base C1 = 36: bank A = scenes, bank B = set list):
//   +0..+7 scenes 1..8, +8..+15 favourites 1..8, +16..+20 mutes Water / Stars / Grain / Strings / Texture,
//   +21 Mute Cosmos, +22 COLLAPSE, +23 MUTATE, +24 FADE OUT, +25 JOURNEY, +26 STORE, +27 HOLD.
// Mute City has no pad note: the 28 notes are all in use, and a 29th (+28, E3 from the default base) would
// take a note people play.
// Note on = the action (toggles flip), note off = nothing. These notes do not play.
template <class P> inline bool LiveEngine::pad(P& p, bool noteOn, bool noteOff, int note)
{
    if (padBase_ < 0 || !(noteOn || noteOff)) return false;
    const int k = (note & 0x7F) - padBase_;
    if (k < 0 || k >= 28) return false;
    if (!noteOn) return true;
    if (k < 8)
    {
        if (p.on(kStore)) { storeScene(p, k); p.quiet(kStore, 0.0f); p.quiet(kScene, (float)(k + 1)); sceneShown_.store(k + 1, std::memory_order_relaxed); }
        else if (scnHas_[k].load(std::memory_order_acquire))
        {
            p.quiet(kScene, (float)(k + 1)); sceneShown_.store(k + 1, std::memory_order_relaxed);
            sceneReq_.store(k + 1, std::memory_order_release);
        }
    }
    else if (k < 16) { p.quiet(kSetList, (float)(k - 7)); favReq_.store(k - 7, std::memory_order_release); }
    else if (k < 21) p.flip(kMuteWater + (k - 16));
    else if (k == 21) p.flip(kMuteCosmos);
    else if (k == 22) p.flip(kCollapse);
    else if (k == 23) mutReq_.store(true, std::memory_order_release);
    else if (k == 24) p.flip(kFadeOut);
    else if (k == 25) p.flip(kJourney);
    else if (k == 26) p.flip(kStore);
    else if (k == 27) p.flip(kHold);
    p.redraw();
    return true;
}

// CC Map: eight knob CCs to Macro 1..4, XY X, XY Y, Horizon, Space. Soft takeover: a knob moves its
// parameter once it reaches (or crosses) the value the parameter has, so nothing jumps.
template <class P> inline bool LiveEngine::cc(P& p, bool isController, int controller, int value)
{
    if (ccBase_ < 0 || !isController) return false;
    const int k = controller - ccBase_;
    if (k < 0 || k >= 8) return false;
    static const int kDst[8] = {kMacro1, kMacro1 + 1, kMacro1 + 2, kMacro1 + 3, kXyX, kXyY, kHorizon, kSpace};
    const int i = kDst[k];
    const float v = (float)(value & 0x7F) * (1.0f / 127.0f);
    const float cur = p.norm(i);
    if (!ccLive_[k] || std::fabs(cur - ccSent_[k]) > 1.5f / 127.0f)
    {   // not picked up (or moved by something else since): wait until the knob meets the value
        const float last = ccLast_[k];
        ccLive_[k] = std::fabs(v - cur) <= 1.5f / 127.0f || (last >= 0.0f && (last - cur) * (v - cur) <= 0.0f);
    }
    ccLast_[k] = v;
    if (!ccLive_[k]) return true;
    p.store(i, v);
    ccSent_[k] = v;
    edited(p, i);
    p.redraw();
    return true;
}

// ---- Swell In (a voice starts) -----------------------------------------------------------------------------------
// A note that starts while no voice sounds opens a swell: every voice started until it ends fades in
// with it (its attack stretched to the swell's end, never shorter than Attack). FADE OUT running: none.
template <class P> inline float LiveEngine::swellMs(P& p, bool newPhrase)
{
    const float sw = p.plain(kSwellIn);
    if (sw <= 0.0f || p.topFading()) return 0.0f;
    const uint64_t now = p.now();
    if (newPhrase)
    {
        if (!p.anyVoice()) swEnd_ = now + (uint64_t)((double)sw * (double)p.sr());
    }
    if (now >= swEnd_) return 0.0f;
    return (float)((double)(swEnd_ - now) * 1000.0 / (double)p.sr());
}

// ---- output (per sample, after the master gain; only while FADE OUT or Safety runs) -----------------------------
inline void LiveEngine::outSample(float& l, float& r)
{
    if (fdRun_)
    {
        fdU_ = clamp(fdU_ + fdRate_, 0.0f, 1.0f);
        const float a = 1.0f - fdU_, g = a * a * a;
        l *= g; r *= g;
    }
    if (safetyOn_)
    {
        const float x = std::max(std::fabs(l), std::fabs(r));
        sfEnv_ += (x > sfEnv_ ? sfEnvA_ : sfEnvR_) * (x - sfEnv_);
        sfRef_ += (sfEnv_ > sfRef_ ? sfRefUp_ : sfRefDn_) * (sfEnv_ - sfRef_);
        const float lim = std::max(2.0f * sfRef_, 0.25f);
        const float t = sfEnv_ > lim ? lim / sfEnv_ : 1.0f;
        sfG_ += (t < sfG_ ? sfGA_ : sfGR_) * (t - sfG_);
        l *= sfG_; r *= sfG_;
    }
}

// After the block: the fade's end (silence: the held notes let go) / its way back.
template <class P> inline void LiveEngine::outEnd(P& p)
{
    if (safetyOn_) sfSnap_.store((int)std::lround(-20.0f * std::log10(std::max(sfG_, 1.0e-4f))), std::memory_order_relaxed);
    if (!fdRun_) return;
    if (fadeLast_ && fdU_ >= 1.0f && !fdDone_) { fdDone_ = true; p.releaseSolo(); p.redraw(); }
    if (!fadeLast_ && fdU_ <= 0.0f) { fdRun_ = false; liveOut_ = safetyOn_; p.redraw(); }
}

// ---- extra state ---------------------------------------------------------------------------------------------
// v43: the eight scenes (normalised values of every parameter; a scene uses the sound ones).
inline void LiveEngine::saveScenes(StateWriter& w) const
{
    w.u8(1);
    w.u8(8);
    w.u16((uint32_t)kNumParams);
    for (int sc = 0; sc < 8; ++sc)
    {
        const bool has = scnHas_[sc].load(std::memory_order_acquire);
        w.u8(has ? 1 : 0);
        if (has) for (int i = 0; i < kNumParams; ++i) w.f32(scn_[sc][i].load(std::memory_order_relaxed));
    }
}

// A scene saved with fewer parameters (an older version) gives the new ones their defaults; one with more
// (a later version) loses the rest. oldDest(i, o): a destination saved over an older (shorter) choice list.
template <class P, class OldDest>
inline bool LiveEngine::readScenes(P& p, const uint8_t* data, size_t size, size_t& z, uint32_t v, OldDest oldDest)
{
    if (!(size >= z + 4 && data[z] == 1)) return false;
    const int ns = std::min((int)data[z + 1], 8);
    const int np = (int)data[z + 2] | ((int)data[z + 3] << 8);
    z += 4;
    for (int s = 0; s < ns && size >= z + 1; ++s)
    {
        const bool has = data[z++] == 1;
        if (!has) continue;
        if (size < z + (size_t)np * 4) break;
        for (int i = 0; i < kNumParams; ++i)
            scn_[s][i].store(i < np ? StateCodec::getF(data + z + (size_t)i * 4, 0.0f, 1.0f)
                                    : p.normOf(i, p.def(i)), std::memory_order_relaxed);
        // Schema < kSchemaVast: Rev Mode had two choices; a scene stores normalised values, so one saved
        // before keeps its Classic / Lush (index / 1).
        if (v < StateCodec::kSchemaVast)
        {
            const float o = scn_[s][kRevMode].load(std::memory_order_relaxed);
            scn_[s][kRevMode].store(p.normOf(kRevMode, o >= 0.5f ? 1.0f : 0.0f), std::memory_order_relaxed);
        }
        if (v < 54)   // schema < 54: the destinations, through their 41- / 42- / 49- / 56-choice lists
            for (int i = 0; i < kNumParams && i < np; ++i)
            {
                const float o = scn_[s][i].load(std::memory_order_relaxed);
                const float d = oldDest(i, o);
                if (d != o) scn_[s][i].store(d, std::memory_order_relaxed);
            }
        scnHas_[s].store(true, std::memory_order_release);
        z += (size_t)np * 4;
    }
    return true;
}

// ---- value texts (UI thread) ---------------------------------------------------------------------------------
template <class P> inline bool LiveEngine::text(P& p, int index, float plain, std::string& out)
{
    char b[32];
    auto secs = [&](float s) {
        if (s < 9.95f) std::snprintf(b, sizeof b, "%.1f s", s);
        else if (s < 100.0f) std::snprintf(b, sizeof b, "%.0f s", s);
        else std::snprintf(b, sizeof b, "%d:%02d", (int)s / 60, (int)s % 60);
        return std::string(b);
    };
    auto clockTxt = [&](int s) { std::snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60); return std::string(b); };
    const int iv = (int)std::lround(plain);
    switch (index)
    {
        case kScene:
        {
            if (iv < 1) { out = "None"; return true; }
            const int st = sceneSnap_.load(std::memory_order_relaxed);
            if (st >= 2000) { out = "Scene " + std::to_string(iv) + " bar"; return true; }
            if (st >= 1000) { out = "To " + std::to_string(iv) + " " + std::to_string(st - 1000) + "%"; return true; }
            out = "Scene " + std::to_string(iv);
            return true;
        }
        case kStore: out = plain >= 0.5f ? "On" : "Off"; return true;   // Off / On: a pad (the scene pads say "STORE + tap")
        case kSceneGlide: out = plain <= 0.0f ? "Jump" : secs(plain); return true;
        case kJourney:
        {
            const int st = jState_.load(std::memory_order_relaxed);
            if (st == 2) { out = "Need 2 scenes"; return true; }
            if (plain < 0.5f) { out = st == 3 ? "Done" : "Off"; return true; }
            if (st != 1) { out = "On"; return true; }   // not started yet (the audio thread starts it)
            const int leg = jLeg_.load(std::memory_order_relaxed), s = jSecs_.load(std::memory_order_relaxed);
            if (leg >= 100) out = "To " + std::to_string(leg - 100 + 1) + " " + clockTxt(s);
            else out = std::to_string(leg / 10 + 1) + ">" + std::to_string(leg % 10 + 1) + " " + clockTxt(s);
            return true;
        }
        case kJrnyLoop: out = plain >= 0.5f ? "Loop" : "Once"; return true;
        case kLeg1Time: case kLeg2Time: case kLeg3Time: case kLeg4Time:
            std::snprintf(b, sizeof b, plain < 9.95f ? "%.1f min" : "%.0f min", plain); out = b; return true;
        case kMuteWater: case kMuteStars: case kMuteGrain: case kMuteStr: case kMuteTex: case kMuteCosmos: case kMuteCity:
        {   // a pad: "Mute Water On"; while its fade runs, which way ("Fading" / "Back in")
            const int k = index == kMuteCosmos ? 5 : (index == kMuteCity ? 6 : index - kMuteWater);
            const bool fadingNow = (muteSnap_.load(std::memory_order_relaxed) >> k) & 1;
            out = fadingNow ? (plain >= 0.5f ? "Fading" : "Back in") : (plain >= 0.5f ? "On" : "Off");
            return true;
        }
        case kInitLayer:
        {   // the pads say what the last tap reset ("Water reset"), else what they do
            static const char* const kName[8] = {"", "Water", "Stars", "Grain", "Strings", "Texture", "Cosmos", "City"};
            const int k = initShown_.load(std::memory_order_relaxed);
            if (iv >= 1 && iv <= 7) out = kName[iv];
            else out = k >= 1 && k <= 7 ? std::string(kName[k]) + " reset" : std::string("Tap a layer");
            return true;
        }
        case kMuteFade: out = secs(plain); return true;
        case kSwellIn: out = plain <= 0.0f ? "Off" : "Swell " + secs(plain); return true;
        case kFadeOut:
        {
            const int f = fadeSnap_.load(std::memory_order_relaxed);
            if (f == -1 && plain >= 0.5f) out = "Silent";
            else if (f > 0 && f < 10000 && plain >= 0.5f) out = "Fading " + clockTxt(f);
            else if (f >= 10000 && plain < 0.5f) out = "Back " + clockTxt(f - 10000);
            else out = plain >= 0.5f ? "On" : "Off";
            return true;
        }
        case kFadeTime: out = secs(plain); return true;
        case kSafety:
        {
            if (plain < 0.5f) { out = "Off"; return true; }
            const int db = sfSnap_.load(std::memory_order_relaxed);
            out = db >= 1 ? "Caught -" + std::to_string(db) + " dB" : "On";
            return true;
        }
        case kSeamless: out = plain <= 0.0f ? "Off" : "Glide " + secs(plain); return true;
        case kSetList:
        {
            if (iv < 1 || iv > 8) { out = "None"; return true; }
            const int pr = p.whole(kFav1 + iv - 1);
            const std::vector<std::string>& names = p.names();
            std::string nm = pr >= 0 && pr < (int)names.size() ? names[(size_t)pr] : std::string("?");
            if (nm.size() > 4 && nm[3] == ' ') nm = nm.substr(4);   // "DRM Velvet Sky" -> "Velvet Sky"
            out = std::to_string(iv) + " " + nm;
            return true;
        }
        case kSound:
        {   // the sound playing, whatever the page lists; "Next:" while it waits for the bar line
            const int pr = soundShown();
            out = (barSnap_.load(std::memory_order_relaxed) & 4) != 0 ? "Next: " : "";
            out += pr >= 0 && pr < (int)sounds_.size() && sounds_.label(pr)[0] ? std::string(sounds_.label(pr)) : p.names()[(size_t)pr];
            return true;
        }
        default: return false;   // choices: their names; DUO: Nebula's
    }
}
