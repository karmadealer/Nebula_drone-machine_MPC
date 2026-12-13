// Nebula - the ports: what each engine may ask of the rest of Nebula, and the thin wrappers that hand them over.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line definitions for class Nebula (Nebula.cpp), included right after the class. An engine never sees Nebula:
// it gets one of these small structs (MutPort, VoicePort, SynthPort, ModPort, LivePort; GuardPort is in the class)
// for the values it must read live at another moment of the block, or write and read again (ARCHITECTURE.md, rule 3).
#pragma once

struct Nebula::MutPort
{
    Nebula& n;
    float plain(int i) const { return n.get(i); }
    int whole(int i) const { return n.getInt(i); }
    bool on(int i) const { return n.getBool(i); }
    float norm(int i) const { return n.getNormalised(i); }
    void setPlain(int i, float v) { n.set(i, v); }
    void setNorm(int i, float v) { n.setNormalised(i, v); }
    const mpc::Param& info(int i) const { return n.param(i); }
};

struct Nebula::VoicePort
{
    Nebula& n;
    VoiceEngine::Hold hold() const { return {n.getBool(kHold), n.getInt(kHoldMode)}; }
    int forced() const { return n.bedAlloc_; }
    int limit() const { return n.voiceLimit_; }
    void sound(Voice& v, bool wasSounding) { n.startSound(v, wasSounding); }
    void release(Voice& v, bool fade) { n.releaseVoice(v, fade); }
};

struct Nebula::SynthPort
{
    Nebula& n;
    float bhCents() const { return n.bh_.cents; }
    void bedGlide(Voice& v) { n.bedGlide(v); }
    float texKeyHz(const Voice& v) const { return n.texKeyHz(v); }
    void assignTones(Voice& v, bool snapNow) { n.assignTones(v, snapNow); }
    float swellMs() { return n.swellMs(true); }
    VoiceClock clock() const { return n.voiceClock(); }
    float human() const { return n.rhythm_.grid.human; }
    static float wowValue(float wow, float wowPh, float flPh) { return ModulationEngine::wowValue(wow, wowPh, flPh); }
    const TextureBank& bank() const { return n.texShare_ ? *n.texShare_ : n.texBank_; }
};

struct Nebula::ModPort
{
    Nebula& n;
    float pressure() const { return n.pressureTarget(); }
    float flySpeed() const { return n.pv(kFlySpeed); }
    float flyDist() const { return n.pv(kFlyDist); }
    int flyDir() const { return n.getInt(kFlyDir); }
    void bedMod(float* raw) const { if (n.under_) n.bedMod(raw); }
};

struct Nebula::LivePort
{
    Nebula& n;
    float plain(int i) const { return n.get(i); }
    int whole(int i) const { return n.getInt(i); }
    bool on(int i) const { return n.getBool(i); }
    float norm(int i) const { return n.getNormalised(i); }
    bool isFloat(int i) const { return n.param(i).kind == mpc::Param::Kind::Float; }
    float def(int i) const { return n.param(i).def; }
    float normOf(int i, float plain) const { return n.param(i).toNormalised(plain); }
    void quiet(int i, float plain) { n.quiet(i, plain); }
    void store(int i, float norm) { n.values_[(size_t)i]->store(norm, std::memory_order_relaxed); }
    void set(int i, float plain) { n.set(i, plain); }
    void flip(int i) { (isGlobal(i) ? n.top_ : &n)->quiet(i, n.getBool(i) ? 0.0f : 1.0f); }   // a global one: the outer instance's
    void texChosen() { n.texMissing_.store(-1, std::memory_order_relaxed); }
    float sr() const { return n.sr_; }
    uint64_t clock() const { return n.clock_; }
    uint64_t now() const { return n.blockClock_ + (uint64_t)std::max(0, n.evPos_); }
    int program() const { return n.currentProgram(); }
    void setProgram(int pr) { n.currentProgram_ = pr; }
    int numPrograms() const { return n.morph_.numPrograms(); }
    float progNorm(int pr, int i) const { return n.morph_.progNorm(pr, i); }
    const std::vector<std::string>& names() const { return n.progs_.names(); }
    float seamSec() const { return n.seamSec(); }
    void keepKey(uint8_t* set) const { if (n.duoKey_) for (int i : kDuoKey) set[i] = 0; }
    bool under() const { return n.under_; }
    bool engOnly() const { return n.engOnly_; }
    bool ownsOutput() const { return !n.inner_ && !n.duoRun_; }
    bool topFading() const { return n.top_->live_.fading(); }
    bool anyVoice() const
    {
        bool any = false;
        for (const auto& v : n.vox_) any = any || v.env.isActive();
        return any;
    }
    bool loading() const { return n.loadingState_.load(std::memory_order_acquire); }
    int padBase() const { return n.padBaseNow(); }
    void mutate() { if (n.mut_.enter()) { n.mutate(); n.mut_.leave(); } }
    void collapse() { n.bh_.press = true; }
    void exDrop() { n.exDrop(); }
    void exTick() { n.exTick(); }
    void exReset() { n.exReset(); }
    bool exPending() const { return n.exReq_.load(std::memory_order_relaxed) >= 0; }
    int takePair() { return n.top_->pairReq_.exchange(0, std::memory_order_acq_rel); }
    void pairGo(int p, uint64_t start) { n.top_->pairGo(p, start); }
    void pairCheck() { n.top_->pairCheck(); }
    bool pairAsked() const { return n.pairReq_.load(std::memory_order_relaxed) != 0; }
    void clearPair() { n.pairReq_.store(0, std::memory_order_relaxed); }
    bool setBusy() const { return n.top_->setSt_.load(std::memory_order_acquire) != 0; }
    void setBedProgram(int pr) { n.top_->setProg_.store(pr, std::memory_order_release); }
    void releaseSolo() { Nebula& s = n.soloE(); s.releaseHeld(); s.publishHeld(); }
    void redraw() { n.dispReq_ = true; }
    void requestDisplayUpdate() { n.requestDisplayUpdate(); }
};

// Would this CPU Guard level cap anything (GuardPort)? Unison and Voices read live after the block (its events may
// have written them); the second engine is thinned too while it plays or is being edited.
inline bool Nebula::guardBites(int level) const
{
    int uni = clamp(getInt(kUnison), 1, kMaxUni);
    if (quality_ == kQEco && uni > kEcoUni) uni = kEcoUni;
    const int vox = clamp(getInt(kVoices), 2, kMaxVoices);
    if (!inner_ && two_ != nullptr && (bedSt_.load(std::memory_order_relaxed) == 2 || view_.load(std::memory_order_relaxed) != 0) && two_->guardBites(level)) return true;
    return kGuardUni[level] < uni || kGuardVox[level] < vox;
}

// ---- the wrappers ----
inline LiveEngine::Transport Nebula::liveTransport(const mpc::ProcessContext& ctx)
{
    const mpc::Transport& t = ctx.transport;
    LiveEngine::Transport o;
    o.playing = t.valid && t.playing && t.ppqValid;
    o.timed = t.valid && t.playing && t.ppqValid && t.tempoValid && t.bpm > 1.0;
    o.bpm = t.bpm; o.ppq = t.ppqPos; o.rate = ctx.sampleRate;
    o.num = t.timeSigNumerator; o.den = t.timeSigDenominator;
    o.frames = ctx.numFrames;
    return o;
}

inline void Nebula::liveTick(const mpc::ProcessContext& ctx)
{
    LivePort p{*this};
    live_.tick(p, liveTransport(ctx));
    if (top_->duoRun_) return;
    const bool moving = live_.shows() || live_.fading();
    const bool tick = moving && clock_ >= dispTick_;
    if ((tick || dispReq_.load(std::memory_order_relaxed)) && clock_ >= dispNext_)
    {
        dispReq_.store(false, std::memory_order_relaxed);
        dispNext_ = clock_ + (uint64_t)(0.1f * sr_);
        if (tick) dispTick_ = clock_ + (uint64_t)sr_;
        requestDisplayUpdate();
    }
}

inline void Nebula::mutate() { exOff(); MutPort p{*this}; mut_.press(p); requestDisplayUpdate(); }
inline void Nebula::startVoice(int n, int vel, bool held) { VoicePort p{*this}; vox_.start(p, n, vel, held); }
inline void Nebula::releaseHeld() { VoicePort p{*this}; vox_.releaseHeld(p); }
inline void Nebula::outTick() { LivePort p{*this}; live_.outTick(p); }
inline bool Nebula::liveMoving() { LivePort p{*this}; return live_.moving(p); }
inline bool Nebula::liveWaits() { LivePort p{*this}; return live_.waits(p); }
inline int64_t Nebula::liveBarIn(const mpc::ProcessContext& ctx) { LivePort p{*this}; return live_.barIn(p, liveTransport(ctx)); }
inline void Nebula::liveReset(bool fresh, bool keepView) { LivePort p{*this}; live_.reset(p, fresh, keepView); }
inline void Nebula::liveEdited(int index) { LivePort p{*this}; live_.edited(p, index); }
inline bool Nebula::livePad(const mpc::MidiEvent& ev) { LivePort p{*this}; return live_.pad(p, ev.isNoteOn(), ev.isNoteOff(), ev.note()); }
inline bool Nebula::liveCc(const mpc::MidiEvent& ev) { LivePort p{*this}; return live_.cc(p, ev.isController(), ev.controller(), ev.controllerValue()); }
inline float Nebula::swellMs(bool newPhrase) { LivePort p{*this}; return live_.swellMs(p, newPhrase); }
inline void Nebula::liveOutEnd() { LivePort p{*this}; live_.outEnd(p); }
inline void Nebula::progGo(int pr, uint64_t start) { LivePort p{*this}; live_.progGo(p, pr, start); }
inline void Nebula::soundView(int type) { LivePort p{*this}; live_.soundView(p, type); }
inline void Nebula::soundSync(int pr) { LivePort p{*this}; live_.soundSync(p, pr); }
