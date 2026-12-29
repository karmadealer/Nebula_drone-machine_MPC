// Nebula - DUO: two engines in one plugin. The SOLO is played; the BED is a second complete Nebula under it.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header: Nebula.cpp includes it after the
// class definition.
//
// 1.77: the two engines are equals. The outer instance (the host's) owns the other one (two_) and what they share; view_
// says which engine is the SOLO and which one the screen shows. Nothing is ever copied between two sounding engines:
//   SET AS BED   the engine that plays keeps playing and becomes the BED, with its notes; the other one is made a copy
//                of its sound (worker thread) and becomes the SOLO. So there is nothing to hear: no gap, no restart.
//   EDIT         the host's calls (parameters, value texts, programs) go to the other engine, then one display update.
//                Each engine keeps its own values, so there is nothing to exchange and nothing to lose.
// Shared values (isGlobal(): DUO itself, Quality, CPU Guard, FADE OUT, Safety, Seamless, Quantize ...) live in the outer
// instance and are mirrored to the other engine. Automation moves the engine that is shown: the host does not say
// where a value comes from. For 80 ms after EDIT the host's values are dropped: they may still be meant for the other.
//
// Life of the resting engine (bedSt_): 0 off, 1 asked for, 2 ready, 3 no memory. The audio thread only asks (0 -> 1)
// and stops (2 -> 0); the looper's worker thread (or prepare() / a state load) makes it and answers 2. In state 2 the
// audio thread alone runs it. Nothing is allocated, locked or parsed while playing.
//
// While DUO runs, processMorph() cuts every block on the absolute 128-sample grid and hands the pieces to duoPiece():
// both engines render without their output stage, the BED gets its level (BED Volume x Drama x Make Room x the on / off
// fade, ramped from grid point to grid point), and FADE OUT, Safety, the limiter and the soft clip work on the sum
// (duoOut(), always the outer instance's). DUO never used: the 1.76 output bit for bit.
//
// What the BED plays (Chords By). As Played: an ordinary Nebula that holds the chord it was given, with its own key,
// Chord Prog and arp. Left Hand / Pads / Auto: chords of the SOLO's key, played by six voices. Roles 0 bass (the tonic
// with Pedal, else the chord's root), 1..3 the triad, 4 a colour tone (ninth or seventh) and 5 a high root or fifth as
// Drama grows. A new chord moves each voice to the nearest note that fits (a common tone stays where it is) and the
// pitch glides there: no note restarts, so nothing clicks. The diminished chord of a key plays its seventh instead of
// the fifth. Every layer of the BED's sound (Drone Voices, Osc semitones, stars, water notes) is kept on the notes of
// the chord.
#pragma once

// ---- the host's calls -------------------------------------------------------------------------------------------
inline AEffect* Nebula::create(audioMasterCallback host)
{
    AEffect* e = mpc::detail::createEffect(new Nebula(), host);
    if (e == nullptr) return nullptr;
    e->dispatcher = &Nebula::hostCall;
    e->setParameter = &Nebula::hostSet;
    e->getParameter = &Nebula::hostGet;
    return e;
}

// The engine whose parameter i the screen shows. The chords of the key have one key, the SOLO's. Any thread.
inline Nebula& Nebula::shown(int i)
{
    if (isGlobal(i)) return *this;
    const int v = view_.load(std::memory_order_acquire);
    bool bed = (v & kEditBed) != 0;
    if (bed && (i == kRoot || i == kScale || i == kTuning || i == kPlanet) && getInt(kBedFrom) != 0) bed = false;
    return bed != ((v & kSoloTwo) != 0) ? *two_ : *this;
}

inline void Nebula::hostSet(AEffect* e, VstInt32 index, float value)
{
    Nebula* p = static_cast<Nebula*>(mpc::detail::self(e));
    if (p == nullptr || index < 0 || index >= kNumParams) return;
    if (!isGlobal(index) && p->editGuard_.load(std::memory_order_relaxed) > 0) { p->dispReq_ = true; return; }
    p->shown(index).setNormalised(index, value);
}

inline float Nebula::hostGet(AEffect* e, VstInt32 index)
{
    Nebula* p = static_cast<Nebula*>(mpc::detail::self(e));
    return p != nullptr && index >= 0 && index < kNumParams ? p->shown(index).getNormalised(index) : 0.0f;
}

inline VstIntPtr Nebula::hostCall(AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr value, void* ptr, float opt)
{
    Nebula* p = static_cast<Nebula*>(mpc::detail::self(e));
    if (p == nullptr) return 0;
    int at = kProgPat;   // any parameter that is not shared: the engine shown
    switch (op)
    {
        case effGetChunk: return ptr == nullptr ? 0 : p->hostSave(static_cast<void**>(ptr));
        case effSetChunk: return p->hostLoad(static_cast<const uint8_t*>(ptr), (size_t)value) ? 1 : 0;
        case effSetProgram:
            // While SET AS BED works, a program chosen already is the new SOLO's.
            if (p->setSt_.load(std::memory_order_acquire) != 0) { p->setProg_.store((int)value, std::memory_order_release); return 0; }
            break;
        case effGetProgram:
            if (p->setProg_.load(std::memory_order_acquire) >= 0) return p->setProg_.load(std::memory_order_relaxed);
            break;
        case effGetProgramName: break;
        case effGetParamDisplay: case effString2Parameter: at = index; break;
        default: return mpc::detail::dispatcher(e, op, index, value, ptr, opt);
    }
    AEffect to = *e;
    to.object = static_cast<mpc::Plugin*>(&p->shown(at));
    return mpc::detail::dispatcher(&to, op, index, value, ptr, opt);
}

// ---- project and preset -------------------------------------------------------------------------------------------
// The framework's chunk of the SOLO, then (not read by older versions) the BED: "NDUO", u32 1, u8 count, count x
// {u8 note, u8 velocity}, u32 size, its own framework chunk.

// Where the values of a framework chunk are (id, position of the plain value) and where it ends. False: damaged.
inline bool Nebula::chunkScan(const uint8_t* d, size_t size, size_t& end, std::vector<std::pair<std::string, size_t>>& at)
{
    if (d == nullptr || size < 12 || std::memcmp(d, "MPCP", 4) != 0) return false;
    const size_t val = StateCodec::get32(d + 4) >= 2 ? 8 : 4;
    const uint32_t n = StateCodec::get32(d + 8);
    size_t pos = 12;
    for (uint32_t k = 0; k < n; ++k)
    {
        if (pos >= size || pos + 1 + d[pos] + val > size) return false;
        at.emplace_back(std::string(reinterpret_cast<const char*>(d + pos + 1), d[pos]), pos + 1 + d[pos]);
        pos += 1 + (size_t)d[pos] + val;
    }
    if (pos + 4 > size || StateCodec::get32(d + pos) > size - pos - 4) return false;
    end = pos + 4 + StateCodec::get32(d + pos);
    return true;
}

// A chunk for one engine alone: the shared values (and `over`) stay as they are. bedM_ held.
inline void Nebula::chunkLoad(Nebula& e, const uint8_t* data, size_t size, const std::vector<Over>& over)
{
    std::vector<uint8_t> buf(data, data + size);
    std::vector<std::pair<std::string, size_t>> at;
    size_t end = 0;
    if (!chunkScan(data, size, end, at)) return;
    for (const Over& o : over)
        for (const auto& a : at)
        {
            if (a.first != param(o.i).id) continue;
            const float v[2] = {param(o.i).toPlain(o.n), o.n};
            std::memcpy(&buf[a.second], v, StateCodec::get32(data + 4) >= 2 ? 8 : 4);
            break;
        }
    e.keepG_.store(true, std::memory_order_release);
    e.internalLoadState(buf.data(), buf.size());
}

inline void Nebula::overGlobals(std::vector<Over>& o) const
{
    for (int i = 0; i < kNumParams; ++i) if (isGlobal(i)) o.push_back({i, getNormalised(i)});
}

inline VstIntPtr Nebula::hostSave(void** out)
{
    std::lock_guard<std::mutex> lk(bedM_);
    Nebula& s = soloE();
    if (&s != this) for (int i = 0; i < kNumParams; ++i) if (isGlobal(i)) s.values_[(size_t)i]->store(getNormalised(i), std::memory_order_relaxed);
    chunkOut_ = s.internalSaveState();
    // The BED: the one that plays or rests, or what a project brought and DUO has not used yet. While SET AS BED works
    // it is the sound on its way down.
    std::vector<uint8_t> bed;
    Note nt[kMaxVoices];
    int n = 0;
    // 1.82.1: a BED Sound chosen while DUO rests replaces the BED when DUO comes on, so the old one is not saved.
    // The first SET AS BED of all: there is no second engine yet, the BED is the sound that plays.
    const bool setting = setSt_.load(std::memory_order_acquire) != 0;
    if (!setting && bedPicked() && bedSt_.load(std::memory_order_acquire) != 2) {}
    else if (!setting && !stash_.empty()) { bed = stash_; n = stashN_; std::copy(stashNt_, stashNt_ + n, nt); }
    else if (setting || (two_ != nullptr && bedHas_))
    {
        Nebula& b = setting ? s : bedE();
        bed = b.internalSaveState();
        const bool in = b.chordNew_.load(std::memory_order_acquire);
        n = std::min((int)(in ? b.chordIn_ : b.chordPub_)[0].load(std::memory_order_acquire), (int)kMaxVoices);
        for (int k = 0; k < n; ++k)
        {
            const uint32_t w = (in ? b.chordIn_ : b.chordPub_)[1 + k / 2].load(std::memory_order_relaxed) >> (16 * (k & 1));
            nt[k] = {(uint8_t)(w & 0x7F), (uint8_t)((w >> 8) & 0x7F)};
        }
    }
    if (!bed.empty())
    {
        const char magic[4] = {'N', 'D', 'U', 'O'};
        chunkOut_.insert(chunkOut_.end(), magic, magic + 4);
        StateCodec::put32(chunkOut_, 1);
        chunkOut_.push_back((uint8_t)n);
        for (int k = 0; k < n; ++k) { chunkOut_.push_back(nt[k].note); chunkOut_.push_back(nt[k].vel); }
        StateCodec::put32(chunkOut_, (uint32_t)bed.size());
        chunkOut_.insert(chunkOut_.end(), bed.begin(), bed.end());
    }
    *out = chunkOut_.data();
    return (VstIntPtr)chunkOut_.size();
}

// BED Sound is not the program of the BED that rests (or that a project brought): the player chose another one since.
// bedM_ held.
inline bool Nebula::bedPicked() const
{
    return clamp(getInt(kBedProg), 0, numPrograms() - 1) != (stash_.empty() ? bedProgCur_.load(std::memory_order_acquire) : stashProg_);
}

// A project, or an MPC preset. While DUO plays, a preset saved without DUO is one sound: it goes to the engine on the
// screen and the other one plays on. Everything else replaces both.
inline bool Nebula::hostLoad(const uint8_t* data, size_t size)
{
    std::lock_guard<std::mutex> lk(bedM_);
    std::vector<std::pair<std::string, size_t>> at;
    size_t end = 0;
    if (!chunkScan(data, size, end, at)) return soloE().internalLoadState(data, size);
    const bool norm = StateCodec::get32(data + 4) >= 2;
    auto value = [&](int i) -> float   // normalised; a parameter the project does not have: its default
    {
        for (const auto& a : at)
        {
            if (a.first != param(i).id) continue;
            float v[2] = {0.0f, -1.0f};
            std::memcpy(v, data + a.second, norm ? 8 : 4);
            if (!std::isfinite(v[0])) break;
            return v[1] >= 0.0f && v[1] <= 1.0f && std::fabs(param(i).toPlain(v[1]) - v[0]) <= 1.0e-4f * (1.0f + std::fabs(v[0])) ? v[1] : param(i).toNormalised(v[0]);
        }
        return param(i).toNormalised(param(i).def);
    };
    const bool duo = value(kDuo) >= 0.5f;
    if (getBool(kDuo) && bedSt_.load(std::memory_order_acquire) == 2 && played_.load(std::memory_order_acquire)
        && setSt_.load(std::memory_order_acquire) == 0 && !duo)
    {
        const bool bed = (view_.load(std::memory_order_acquire) & kEditBed) != 0;
        Nebula& e = engine(bed);
        std::vector<Over> over;
        overGlobals(over);
        for (int i : kDuoKey) over.push_back({i, e.getNormalised(i)});
        if (bed) for (int i : {(int)kHold, (int)kHoldMode}) over.push_back({i, e.getNormalised(i)});
        chunkLoad(e, data, end, over);
        return true;
    }

    // SET AS BED in the middle: called off. Its copy is thrown away (the audio thread never ran it).
    setReq_.store(false, std::memory_order_release);
    int set = setSt_.load(std::memory_order_acquire);
    while (set == 4) { Looper::yield(); set = setSt_.load(std::memory_order_acquire); }
    while ((set == 1 || set == 2) && !setSt_.compare_exchange_weak(set, 3, std::memory_order_acq_rel)) {}
    if (set == 2) { bedSt_.store(1, std::memory_order_release); bedHas_ = false; }
    const int chosen = setProg_.exchange(-1, std::memory_order_acq_rel);
    if (chosen >= 0) soloE().currentProgram_ = chosen;
    editTo(false);
    const uint8_t* x = nullptr;   // the extra state
    for (size_t p = at.empty() ? 12 : at.back().second + (norm ? 8 : 4); p + 12 <= end; p = end) x = data + p + 4;
    const uint32_t v = x != nullptr && std::memcmp(x, "NEBX", 4) == 0 ? StateCodec::get32(x + 4) : 0;
    for (int i = 0; i < kNumParams; ++i) if (isGlobal(i)) values_[(size_t)i]->store(value(i), std::memory_order_relaxed);
    Nebula& s = soloE();
    if (&s == this) { keepG_.store(false, std::memory_order_release); internalLoadState(data, end); }
    else chunkLoad(s, data, end, {});
    if (v < 55) quiet(kBedFrom, duo || getInt(kDuoChords) != 0 ? (float)fromChords(getInt(kDuoChords)) : 0.0f);
    for (int i : {(int)kSetBed, (int)kEdit}) quiet(i, 0.0f);
    // 1.81 (schema 57): NEW CHORD waiting for a chord comes back with the project while its DUO is on (it waits until
    // the BED runs). Older projects open with it off, as before.
    if (v < 57 || !duo) quiet(kNewChord, 0.0f);

    stash_.clear(); stashN_ = 0;
    if (size >= end + 13 && std::memcmp(data + end, "NDUO", 4) == 0 && StateCodec::get32(data + end + 4) == 1)
    {
        const size_t n = data[end + 8], p = end + 9 + 2 * n;
        if (n <= (size_t)kMaxVoices && size >= p + 4 && StateCodec::get32(data + p) <= size - p - 4)
        {
            stash_.assign(data + p + 4, data + p + 4 + StateCodec::get32(data + p));
            stashProg_ = clamp(getInt(kBedProg), 0, numPrograms() - 1);
            for (size_t k = 0; k < n; ++k) stashNt_[stashN_++] = {(uint8_t)(data[end + 9 + 2 * k] & 0x7F), (uint8_t)clamp((int)data[end + 10 + 2 * k], 1, 127)};
        }
    }
    if (bedSt_.load(std::memory_order_acquire) != 2)
    {   // ready when the project opens
        if (stash_.empty()) bedHas_ = false;
        std::memcpy(bedLoad_, s.loadVoicing_, sizeof bedLoad_);
        if (!duo || !bedMake(kJobResume)) { int one = 1; bedSt_.compare_exchange_strong(one, 0, std::memory_order_acq_rel); }
    }
    else if (!duo) bedHas_ = false;            // the BED that plays fades out
    else if (!stash_.empty()) stashLoad(bedE());   // ... or goes over to the project's sound and chord
    else pairNow_.store(true, std::memory_order_release);
    viewShow();
    return true;
}

// The BED a project brought, into the engine e. bedM_ held.
inline void Nebula::stashLoad(Nebula& e)
{
    std::vector<Over> over;
    overGlobals(over);
    chunkLoad(e, stash_.data(), stash_.size(), over);
    for (int k = 0; k < 4; ++k)
    {
        auto w = [&](int j) { return j < stashN_ ? (uint32_t)stashNt_[j].note | ((uint32_t)stashNt_[j].vel << 8) : 0u; };
        e.chordIn_[1 + k].store(w(2 * k) | (w(2 * k + 1) << 16), std::memory_order_relaxed);
    }
    e.chordIn_[0].store((uint32_t)stashN_, std::memory_order_relaxed);
    e.chordNew_.store(true, std::memory_order_release);
    // 1.82.1: the chunk's own program (loadExtraState() has selected it). BED Sound follows it: in a project saved while
    // SET AS BED worked, or while a new sound waited for the bar line, it names another one.
    const int pr = e.currentProgram();
    e.live_.seeProgram(pr); e.live_.setSoundShown(pr);
    quiet(kBedProg, (float)pr); e.quiet(kBedProg, (float)pr);   // e's copy too: it is saved with it
    bedProgCur_.store(pr, std::memory_order_release);
    stash_.clear(); stashN_ = 0;
    bedHas_ = true;
}

// ---- making engines -----------------------------------------------------------------------------------------------
inline Nebula::~Nebula()
{
    looper_.stopWorker();   // its thread may be making an engine
    delete two_;
}

// This engine becomes the BED / the SOLO. Its voices go on.
inline void Nebula::bedRole(bool bed)
{
    under_ = bed; isBed_ = false;
    drama_ = dramaT_ = 0.5f; bloom_ = bloomT_ = roomDark_ = 0.0f;
    bedChord_ = 0; bedUp_ = 0; bedSig_ = 0; bedMask_ = 0;
    for (int& r : role_) r = -1;
}

// A clean start at the right rate. The engine is not running.
inline void Nebula::engineFresh(Nebula& e)
{
    if (e.bedRate_ != bedRate_) { e.bedRate_ = bedRate_; e.prepare(bedRate_, kFxTick); }
    else { e.engOnly_ = true; e.hardResetPending_ = true; e.reset(); e.engOnly_ = false; }
    e.stateLoadPending_.store(false, std::memory_order_release);
}

// The engine that does not play. Resume: the BED as it was left, a project's, or the program of BED Sound. Clone: the
// sound that is being played, for the new SOLO of SET AS BED.
inline bool Nebula::bedMake(int job)
{
    if (inner_ || bedRate_ <= 0.0 || bedSt_.load(std::memory_order_acquire) == 2) return false;
    int st = 3;
    try
    {
        if (two_ == nullptr)
        {
            Nebula* t = new Nebula(this);
            t->texShare_ = &texBank_; t->host_ = host_; t->effect_ = effect_;
            two_ = t;
        }
        Nebula& b = bedE();
        making_.store(&b, std::memory_order_release);
        if (&b != this) for (int i = 0; i < kNumParams; ++i) if (isGlobal(i)) b.values_[(size_t)i]->store(getNormalised(i), std::memory_order_relaxed);
        if (job == kJobClone)
        {
            const std::vector<uint8_t> c = soloE().internalSaveState();
            std::vector<Over> over;
            overGlobals(over);
            for (int i : {(int)kHold, (int)kLoopOn, (int)kProgPat}) over.push_back({i, 0.0f});   // a SOLO to play with
            chunkLoad(b, c.data(), c.size(), over);
            b.currentProgram_ = soloE().currentProgram_; b.live_.seeProgram(b.currentProgram_); b.live_.setSoundShown(soloE().sndShown());
            b.looper_.reset();
            b.bedRole(false);
            stash_.clear(); stashN_ = 0;
        }
        else
        {
            const int pr = clamp(getInt(kBedProg), 0, numPrograms() - 1);
            const bool force = pairNow_.exchange(false, std::memory_order_acq_rel);
            const bool picked = bedPicked();
            if (!stash_.empty() && !force && !picked) stashLoad(b);
            else if (force || picked || !bedHas_)
            {
                stash_.clear(); stashN_ = 0;
                for (int i = 0; i < kNumParams; ++i) if (isLive(i) && !isGlobal(i)) b.quiet(i, param(i).def);
                b.live_.clearScenes();
                b.setProgram(pr);
                b.quiet(kHold, 1.0f);
                b.looper_.reset();
                b.chordN_ = 0; b.chordPublish();
                bedProgCur_.store(pr, std::memory_order_release);
            }
            b.bedRole(true);
            std::memcpy(b.bedSaved_, bedLoad_, sizeof bedLoad_);
        }
        engineFresh(b);
        bedHas_ = true;
        ++bedGen_;
        st = 2;
    }
    catch (...) { st = 3; }
    making_.store(nullptr, std::memory_order_release);
    bedSt_.store(st, std::memory_order_release);
    return st == 2;
}

// The looper's worker thread.
inline void Nebula::bedJob(void* self)
{
    Nebula& n = *static_cast<Nebula*>(self);
    std::lock_guard<std::mutex> lk(n.bedM_);
    if (n.bedSt_.load(std::memory_order_acquire) != 1) return;
    const int job = n.job_.load(std::memory_order_acquire);
    if (job == kJobResume)
    {   // DUO switched on by hand: a fresh voicing, and the BED plays even if it was let go before
        std::memset(n.bedLoad_, 0xFF, sizeof n.bedLoad_);
        if (n.getInt(kBedChord) == 0) n.quiet(kBedChord, 1.0f);
        if (n.two_ != nullptr && n.stash_.empty()) n.bedE().quiet(kHold, 1.0f);
    }
    n.bedMake(job);
}

// End of prepare() (processing stopped, bedM_ held).
inline void Nebula::duoPrepare()
{
    if (setSt_.load(std::memory_order_relaxed) != 0) soloE().bedRole(false);
    setSt_.store(0, std::memory_order_relaxed); setReq_.store(false, std::memory_order_relaxed); setProg_.store(-1, std::memory_order_relaxed);
    played_.store(false, std::memory_order_relaxed); editGuard_.store(0, std::memory_order_relaxed);
    shellClk_ = shellDisp_ = shellTick_ = 0;
    queueN_ = ncKeys_ = msgLeft_ = 0;
    std::memset(ncDown_, 0, sizeof ncDown_);
    bedRate_ = (double)sr_;
    bedSt_.store(0, std::memory_order_release);
    roomAtk_ = 1.0f - std::exp(-(float)kFxTick / (0.15f * sr_));
    roomRel_ = 1.0f - std::exp(-(float)kFxTick / (1.2f * sr_));
    if (&soloE() != this) { two_->bedRate_ = bedRate_; two_->prepare(bedRate_, kFxTick); }
    if (getBool(kDuo)) bedMake(kJobResume);
    viewShow();
}

// ---- the screen ---------------------------------------------------------------------------------------------------
// Any thread. EDIT: the engine the host sees.
inline bool Nebula::editTo(bool bed)
{
    if (bed && (bedSt_.load(std::memory_order_acquire) != 2 || !getBool(kDuo) || setSt_.load(std::memory_order_acquire) != 0)) bed = false;
    const int was = bed ? view_.fetch_or(kEditBed, std::memory_order_acq_rel) : view_.fetch_and(~(int)kEditBed, std::memory_order_acq_rel);
    if (((was & kEditBed) != 0) != bed) editGuard_.store((int)(0.08f * sr_), std::memory_order_relaxed);
    viewShow();
    return bed;
}

inline void Nebula::viewShow()
{
    const bool bed = (view_.load(std::memory_order_acquire) & kEditBed) != 0;
    const float v = !getBool(kDuo) ? 0.0f : bed ? 2.0f : 1.0f;
    if (get(kDuoView) != v || getBool(kEdit) != bed) dispReq_ = true;
    quiet(kEdit, bed ? 1.0f : 0.0f);
    quiet(kDuoView, v);
}

// What SET AS BED answers, for two seconds.
inline void Nebula::say(int msg) { msg_.store(msg, std::memory_order_relaxed); msgLeft_ = msg != kMsgNone ? (int)(2.0f * sr_) : 0; dispReq_ = true; }

inline void Nebula::duoDisplay(int n)
{
    shellClk_ += (uint64_t)n;
    if (msgLeft_ > 0 && (msgLeft_ -= n) <= 0) say(kMsgNone);
    const int g = editGuard_.load(std::memory_order_relaxed);
    if (g > 0) { editGuard_.store(std::max(0, g - n), std::memory_order_relaxed); if (g <= n) dispReq_ = true; }
    bool move = live_.fading() || engine((view_.load(std::memory_order_relaxed) & kEditBed) != 0).live_.shows();
    if (two_ != nullptr && two_->dispReq_.exchange(false, std::memory_order_relaxed)) dispReq_ = true;
    const bool tick = move && shellClk_ >= shellTick_;
    if ((tick || dispReq_.load(std::memory_order_relaxed)) && shellClk_ >= shellDisp_)
    {
        dispReq_.store(false, std::memory_order_relaxed);
        shellDisp_ = shellClk_ + (uint64_t)(0.1f * sr_);
        if (tick) shellTick_ = shellClk_ + (uint64_t)sr_;
        requestDisplayUpdate();
    }
}

// ---- the key --------------------------------------------------------------------------------------------------
// The seven notes chords are built on: the Scale; Free and the five-note scale count as natural minor.
inline uint16_t Nebula::duoScale(int scale)
{
    const uint16_t m = Harmony::scaleMask(scale);
    int n = 0;
    for (int k = 0; k < 12; ++k) n += (m >> k) & 1;
    return n == 7 ? m : Harmony::scaleMask(1);
}

// Semitones above the key's root of chord c (1..7 = the scale's chords, 8 = Open): root, third, fifth, colour
// (-1 = none). Diminished: root, third, seventh. Open: root, root, fifth.
inline void Nebula::duoChordPcs(uint16_t mask, int c, int* o)
{
    int p[7], n = 0;
    for (int k = 0; k < 12 && n < 7; ++k) if ((mask >> k) & 1) p[n++] = k;
    const int d = c == 8 ? 0 : clamp(c - 1, 0, 6);
    auto up = [&](int s) { return p[(d + s) % 7]; };
    o[0] = up(0); o[1] = up(2); o[2] = up(4);
    const bool dim = Harmony::pc(o[2] - o[0]) == 6;
    if (dim) o[2] = up(6);
    o[3] = Harmony::pc(up(1) - o[0]) == 2 ? up(1) : (dim || c == 8 ? -1 : up(6));
    if (c == 8) o[1] = o[0];
}

// Left Hand: the chord of one key. A note outside the scale plays the chord of the scale note below it.
inline int Nebula::duoDegree(int note)
{
    Nebula& s = soloE();
    const uint16_t m = duoScale(s.getInt(kScale));
    const int rel = Harmony::pc(note - s.getInt(kRoot));
    int d = 0;
    for (int k = 0; k <= rel; ++k) d += (m >> k) & 1;
    return clamp(d, 1, 7);
}

// The four key parameters as they are, unless a program or a project is being written right now (see reset()).
inline void Nebula::duoKeepKey()
{
    const int w = writeRun_.load(std::memory_order_relaxed);
    if (w > 1 && w != kQuality) return;
    for (int k = 0; k < 4; ++k) duoKeyN_[k] = getNormalised(kDuoKey[k]);
    duoKeyOk_ = true;
}

// ---- SET AS BED (audio thread, on the grid) -------------------------------------------------------------------------
// The engine that plays keeps its notes from the press on and takes no more keys. Then: an old BED fades (0.6 s), the
// worker makes its engine a copy of the sound, the two change places. Keys pressed meanwhile wait for the new SOLO.
inline void Nebula::setTick(Nebula& s)
{
    int set = setSt_.load(std::memory_order_relaxed);
    if (set == 3)
    {   // a project was loaded in the middle
        s.bedRole(false);
        queueN_ = 0;
        setSt_.store(set = 0, std::memory_order_release);
        say(kMsgNone);
    }
    if (setReq_.exchange(false, std::memory_order_acq_rel) && set == 0)
    {
        if (view_.load(std::memory_order_relaxed) & kEditBed) say(kMsgIsBed);
        else if (!s.chordTake()) say(kMsgHold);
        else
        {
            s.bedRole(true);
            quiet(kDuo, 1.0f); quiet(kBedFrom, 0.0f); quiet(kNewChord, 0.0f); quiet(kDuoPair, 0.0f);
            quiet(kBedVol, 0.0f); quiet(kDrama, 50.0f);   // as it sounds now
            setG_ = 1.0f;
            queueN_ = 0;
            setSt_.store(set = 1, std::memory_order_release);
            say(kMsgBusy);
            viewShow();
        }
    }
    const int st = bedSt_.load(std::memory_order_acquire);
    if (set == 1 && (st == 0 || st == 3 || (st == 2 && (duoGen_ != bedGen_ || (duoG0_ <= 0.0f && duoG1_ <= 0.0f)))))
    {
        if (!setSt_.compare_exchange_strong(set, 2, std::memory_order_acq_rel)) return;
        job_.store(kJobClone, std::memory_order_release);
        bedSt_.store(1, std::memory_order_release);
        looper_.requestJob();
    }
    else if (set == 2 && st == 2) { if (setSt_.compare_exchange_strong(set, 4, std::memory_order_acq_rel)) setSwap(); }
    else if (set == 2 && st == 3 && setSt_.compare_exchange_strong(set, 4, std::memory_order_acq_rel))
    {   // no memory: the chord stays, held by HOLD
        s.bedRole(false);
        quiet(kDuo, 0.0f);
        bedSt_.store(0, std::memory_order_release);
        setSt_.store(0, std::memory_order_release);
        setProg_.store(-1, std::memory_order_relaxed);
        say(kMsgNoRam);
        viewShow();
    }
}

inline void Nebula::setSwap()
{
    view_.fetch_xor(kSoloTwo, std::memory_order_acq_rel);
    Nebula &s = soloE(), &b = bedE();
    duoGen_ = bedGen_;
    duoG_ = duoG0_ = duoG1_ = 1.0f;   // the BED is as loud as it was a sample ago
    room_ = 0.0f; duoChord_ = 0;
    bedProgCur_.store(b.currentProgram(), std::memory_order_relaxed);
    quiet(kBedProg, (float)b.currentProgram());
    const int pr = setProg_.exchange(-1, std::memory_order_acq_rel);
    if (pr >= 0) { s.duoKey_ = true; s.progGo(pr, s.clock_); s.soundSync(pr); }
    setSt_.store(0, std::memory_order_release);
    say(kMsgDone);
    viewShow();
}

// ---- As Played: the chord of the BED --------------------------------------------------------------------------------
// The notes that are down or held become this engine's chord and go on by themselves. False: none.
inline bool Nebula::chordTake()
{
    int n = 0;
    for (auto& v : vox_)
    {
        if (!v.env.isActive() || !(v.gate || v.held)) continue;
        v.held = true; v.gate = false;
        chord_[n++] = {(uint8_t)v.note, (uint8_t)clamp((int)std::lround((v.vel - 0.55f) / 0.45f * 127.0f), 1, 127)};
    }
    if (n == 0) return false;
    chordN_ = n;
    chordPublish();
    quiet(kHold, 1.0f);
    vox_.handOver();   // no key stays down, the pressure eases off like a hand, HOLD on
    publishHeld();
    return true;
}

inline void Nebula::chordPublish()
{
    auto w = [&](int j) { return j < chordN_ ? (uint32_t)chord_[j].note | ((uint32_t)chord_[j].vel << 8) : 0u; };
    for (int k = 0; k < 4; ++k) chordPub_[1 + k].store(w(2 * k) | (w(2 * k + 1) << 16), std::memory_order_relaxed);
    chordPub_[0].store((uint32_t)chordN_, std::memory_order_release);
}

inline void Nebula::chordStart()
{
    if (chordN_ == 0)
    {   // never given one: the first chord of the key
        int rel[4];
        duoChordPcs(duoScale(getInt(kScale)), 1, rel);
        const int r = 36 + clamp(getInt(kRoot), 0, 11);
        for (int n : {r, r + rel[2] - rel[0], r + 12 + rel[1] - rel[0], r + 24}) chord_[chordN_++] = {(uint8_t)n, 90};
        chordPublish();
    }
    evPos_ = 0;
    for (int k = 0; k < chordN_; ++k) startVoice(chord_[k].note, chord_[k].vel, true);
    for (auto& v : vox_) if (v.held) v.gate = false;
    publishHeld();
}

inline void Nebula::chordStop(bool fade)
{
    for (auto& v : vox_) if (v.env.isActive() && v.role < 0 && (v.gate || v.held)) releaseVoice(v, fade);
    publishHeld();
}

// One more note of a new chord.
inline void Nebula::chordPut(int note, int vel)
{
    for (int k = 0; k < chordN_; ++k) if (chord_[k].note == note) return;
    if (chordN_ >= kMaxVoices) return;
    chord_[chordN_++] = {(uint8_t)note, (uint8_t)clamp(vel, 1, 127)};
    chordPublish();
    evPos_ = 0;
    startVoice(note, vel, true);
    for (auto& v : vox_) if (v.held) v.gate = false;
    publishHeld();
}

// The BED's HOLD and RELEASE (EDIT BED): HOLD off or RELEASE lets the chord go, HOLD on brings it back. Start of a block.
inline void Nebula::bedHold()
{
    const bool rel = getBool(kReleaseBtn);
    if (vox_.releaseEdge(rel)) { quiet(kHold, 0.0f); dispReq_ = true; }
    vox_.seeMode(getInt(kHoldMode));
    const bool hold = getBool(kHold);
    if (!vox_.holdEdge(hold)) return;
    if (isBed_) top_->quiet(kBedChord, hold ? (float)top_->duoLast_ : 0.0f);
    else if (hold) chordStart();
    else chordStop(true);
    dispReq_ = true;
}

// Chords By changed, or a project brought a chord. On the grid.
inline void Nebula::duoMode(Nebula& b, bool fresh)
{
    const bool chords = getInt(kBedFrom) != 0;
    bool start = fresh;
    if (b.chordNew_.exchange(false, std::memory_order_acq_rel))
    {
        b.chordN_ = std::min((int)b.chordIn_[0].load(std::memory_order_relaxed), (int)kMaxVoices);
        for (int k = 0; k < b.chordN_; ++k)
        {
            const uint32_t w = b.chordIn_[1 + k / 2].load(std::memory_order_relaxed) >> (16 * (k & 1));
            b.chord_[k] = {(uint8_t)(w & 0x7F), (uint8_t)clamp((int)((w >> 8) & 0x7F), 1, 127)};
        }
        b.chordPublish();
        if (!b.isBed_) { b.chordStop(true); start = true; }
    }
    if (chords && !b.isBed_)
    {
        b.chordStop(false);
        b.isBed_ = true; b.bedChord_ = 0; b.bedMask_ = 0; b.bedSig_ = 0;
        duoChord_ = 0;
        if (!fresh && b.vox_.holdLatched() && getInt(kBedChord) == 0) quiet(kBedChord, (float)duoLast_);
    }
    else if (!chords && b.isBed_)
    {
        if (b.chordN_ == 0)   // nothing was ever played for it: the chord it has
        {
            for (int r : b.role_) if (r >= 0) b.chord_[b.chordN_++] = {(uint8_t)b.vox_[r].note, 90};
            b.chordPublish();
        }
        for (int r = 0; r < kRoles; ++r) b.bedSet(r, -1, false);
        b.isBed_ = false; b.bedChord_ = 0; b.bedMask_ = 0;
        start = true;
    }
    if (start && !chords && b.getBool(kHold)) { b.vox_.latch(true); b.chordStart(); }
}

// ---- parameterChanged() of a live parameter (any thread): the LiveEngine's, DUO's and the examples' -------------
inline void Nebula::liveParamChanged(int index, float plain, bool inRun)
{
    if (inRun || loadingState_.load(std::memory_order_acquire) || adopting_.load(std::memory_order_relaxed)) return;
    if (index == kDuoChords) { quiet(kBedFrom, (float)fromChords((int)std::lround(plain))); return; }   // old automation
    if (index >= kSetBed)
    {   // the outer instance
        if (index == kSetBed) { if (plain >= 0.5f) { quiet(kSetBed, 0.0f); const int m = msg_.load(std::memory_order_relaxed); if (m != kMsgBusy && m != kMsgDone) setReq_.store(true, std::memory_order_release); } }
        else if (index == kEdit) editTo(plain >= 0.5f);
        else if (index == kNewChord && !getBool(kDuo)) quiet(kNewChord, 0.0f);
        else if (index == kDuoView) viewShow();   // shows, never sets
        requestDisplayUpdate();
        return;
    }
    LivePort p{*this};
    if (index < kSndType) { live_.paramChanged(p, index, plain); return; }   // Scene, Set List, Init Layer
    if (index >= kExample) { exChanged(index, plain); return; }
    if (index == kDuoPair && plain >= 0.5f) { pairReq_.store((int)std::lround(plain), std::memory_order_release); requestDisplayUpdate(); }
    if (index > kSound) return;   // DUO: read by the audio thread
    live_.soundChanged(p, index, plain);   // the SOUNDS page: a type or a page only browses, a sound changes the program
}

// ---- value texts of the live parameters (UI thread) ------------------------------------------------------------
inline bool Nebula::liveText(int index, float plain, std::string& out)
{
    LivePort p{*this};
    return live_.text(p, index, plain, out) || duoText(index, plain, out);
}
