// Nebula - DUO on the audio thread: the outer instance (pieces, MIDI, the output stage), Auto and the pairs, the
// BED (its chords and voices), and the value texts.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header: Nebula.cpp includes it after the
// class definition. How DUO works: the notes at the top of NebulaDuo.h (host calls, projects, making engines, the
// screen, the key, SET AS BED, As Played).
#pragma once

// ---- audio thread, outer instance -------------------------------------------------------------------------------
inline void Nebula::duoSend(int chord, int vel, int at)
{
    if (bedMidiN_ >= kMaxMidiEvents) return;
    mpc::MidiEvent& e = bedMidi_[bedMidiN_++];
    e.sampleOffset = at; e.size = 3;
    e.data[0] = 0xF4; e.data[1] = (uint8_t)chord; e.data[2] = (uint8_t)clamp(vel, 1, 127);
    duoChord_ = chord;
    if (chord != 0) duoLast_ = chord;
    if (getInt(kBedChord) != chord) { quiet(kBedChord, (float)chord); dispReq_ = true; }
}

// One note or poly-pressure event: true = it belongs to the BED (a chord, or the release of one).
inline bool Nebula::duoTakes(const mpc::MidiEvent& ev, Nebula& s, bool ready)
{
    const bool on = ev.isNoteOn(), off = ev.isNoteOff();
    const int from = getInt(kBedFrom);
    if (from == 0 || (!on && !off && ev.status() != 0xA0)) return false;
    const int n = ev.data[1] & 0x7F, pb = padBaseNow();
    if (!on && s.vox_.keyDown(n)) return false;   // the SOLO holds this key (played before DUO, the split or the mode changed)
    int chord = 0;
    if (from != 1)
    {   // Auto leaves every key to the SOLO; with Pad Notes on, its chord notes are taps
        if (from == 3 && pb < 0) return false;
        const int k = n - (pb >= 0 ? pb + 8 : 36);
        if (k < 0 || k > 7) return false;
        chord = k + 1;
    }
    else
    {
        if (pb >= 0 && n >= pb && n < pb + 28) return false;       // Pad Notes keep their notes
        if (s.mod_.flySrc() != 0 && n == s.mod_.flyNote()) return false;       // so does the Flyby trigger
        if (n >= getInt(kDuoSplit)) return false;
        chord = duoDegree(n);
    }
    if (on) duoLast_ = chord;
    if (on && ready) { duoSend(chord, ev.velocity(), ev.sampleOffset); leadTap_ = true; }
    return true;
}

inline void Nebula::newChordEnd()
{
    std::memset(ncDown_, 0, sizeof ncDown_);
    ncKeys_ = 0;
    quiet(kNewChord, 0.0f);
    dispReq_ = true;
}

// 1.79 Chord Pad: a tap arms NEW CHORD (the next chord played is the BED's); a second tap before a key disarms it.
// Nothing while the BED is not running. 1.81: with Auto and Chord Bars Taps, a tap is a step of the progression.
inline void Nebula::chordPadTap(Nebula* b)
{
    if (b == nullptr || !getBool(kDuo)) return;
    if (b->isBed_ && getInt(kBedFrom) == 3 && getInt(kDuoBars) == nebduo::kTaps) { leadNext_ = true; return; }
    if (!getBool(kNewChord)) { quiet(kNewChord, 1.0f); dispReq_ = true; }
    else if (ncKeys_ == 0) newChordEnd();
}

// Who gets each event. b = the BED while it runs. What is left in ctx is the SOLO's (in place: subMidi_).
inline void Nebula::duoMidi(mpc::ProcessContext& ctx, Nebula& s, Nebula* b, bool want)
{
    if (setSt_.load(std::memory_order_relaxed) != 0)
    {   // SET AS BED is at work: keys wait for the new SOLO
        const int pad = getInt(kChordPad);
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            const int n = ev.data[1] & 0x7F;
            if (ev.isAllNotesOff()) queueN_ = 0;
            if (!ev.isNoteOn() && !ev.isNoteOff()) continue;
            if (n == pad) continue;   // 1.79 Chord Pad: never a note
            int k = 0;
            for (int q = 0; q < queueN_; ++q) if ((queue_[q].data[1] & 0x7F) != n) queue_[k++] = queue_[q];
            queueN_ = k;
            if (ev.isNoteOn() && queueN_ < kQueue) { queue_[queueN_] = ev; queue_[queueN_++].sampleOffset = 0; }
        }
        ctx.numMidiEvents = 0;
        return;
    }
    if (queueN_ > 0)
    {
        const int q = std::min(queueN_, kMaxMidiEvents - ctx.numMidiEvents);
        std::memmove(subMidi_ + q, subMidi_, sizeof(mpc::MidiEvent) * (size_t)ctx.numMidiEvents);
        std::copy(queue_, queue_ + q, subMidi_);
        ctx.numMidiEvents += q;
        queueN_ = 0;
    }
    // 1.81: NEW CHORD waits while the BED is being made (a project just opened); it ends when DUO is off or has no RAM.
    if (getBool(kNewChord) && b == nullptr && (!want || bedSt_.load(std::memory_order_relaxed) == 3)) newChordEnd();
    const bool editBed = b != nullptr && (view_.load(std::memory_order_relaxed) & kEditBed) != 0;
    const int pb = padBaseNow(), pad = getInt(kChordPad);
    int k = 0;
    for (int e = 0; e < ctx.numMidiEvents; ++e)
    {
        const mpc::MidiEvent& ev = ctx.midi[e];
        const int n = ev.data[1] & 0x7F;
        if (n == pad && (ev.isNoteOn() || ev.isNoteOff() || ev.status() == 0xA0))
        {   // 1.79 Chord Pad: its note on is a tap of NEW CHORD; the note never plays (it wins over Pad Notes)
            if (ev.isNoteOn()) chordPadTap(b);
            continue;
        }
        if (editBed && b->liveCc(ev)) continue;   // the mapped knobs turn what the screen shows
        if (ev.isNoteOn() && b != nullptr && getBool(kNewChord) && !(pb >= 0 && n >= pb && n < pb + 28) && !(s.mod_.flySrc() != 0 && n == s.mod_.flyNote()))
        {
            if (ncKeys_ == 0)
            {   // the first key: the old chord lets go
                if (getInt(kBedFrom) != 0)
                {
                    for (int r = 0; r < kRoles; ++r) b->bedSet(r, -1, false);
                    b->isBed_ = false; b->bedChord_ = 0; b->bedMask_ = 0;
                    quiet(kBedFrom, 0.0f); b->quiet(kBedFrom, 0.0f);
                }
                b->chordStop(false);
                b->chordN_ = 0;
                b->quiet(kHold, 1.0f); b->vox_.latch(true);
            }
            if (!ncDown_[n]) { ncDown_[n] = true; ++ncKeys_; }
            b->chordPut(n, ev.velocity());
            continue;
        }
        if (ncDown_[n] && (ev.isNoteOff() || ev.status() == 0xA0))
        {
            if (ev.isNoteOff()) { ncDown_[n] = false; if (--ncKeys_ == 0) newChordEnd(); }
            continue;
        }
        if (ncKeys_ > 0 && ev.isAllNotesOff()) newChordEnd();
        if (want && duoTakes(ev, s, b != nullptr))
        {
            if (b == nullptr && ev.isNoteOn()) { quiet(kBedChord, (float)duoLast_); dispReq_ = true; }   // still being made: the chord waits for it
            continue;
        }
        if (k != e) subMidi_[k] = ev;
        ++k;
    }
    ctx.numMidiEvents = k;
}

inline void Nebula::duoPiece(mpc::ProcessContext& ctx)
{
    const int n = ctx.numFrames, ph = (int)(soloE().clock_ % (uint64_t)kFxTick);
    played_.store(true, std::memory_order_relaxed);
    if (ph == 0) setTick(soloE());
    Nebula& s = soloE();
    const bool want = getBool(kDuo);
    const int set = setSt_.load(std::memory_order_relaxed);
    int st = bedSt_.load(std::memory_order_acquire);
    if (want && st == 0 && set == 0)
    {
        int z = 0;
        job_.store(kJobResume, std::memory_order_release);
        if (bedSt_.compare_exchange_strong(z, 1, std::memory_order_acq_rel)) looper_.requestJob();
    }
    if (!want && st == 3) bedSt_.store(0, std::memory_order_release);
    if (st != duoShown_) { duoShown_ = st; dispReq_ = true; }
    if (want != (getInt(kDuoView) != 0)) { if (!want) editTo(false); viewShow(); }
    if (two_ != nullptr && st != 1 && ph == 0)
        for (int i = 0; i < kNumParams; ++i)
            if (globalAt_[i] && two_->getNormalised(i) != getNormalised(i)) two_->values_[(size_t)i]->store(getNormalised(i), std::memory_order_relaxed);
    outTick();

    bool run = st == 2 && set < 2, fresh = false;
    if (run && duoGen_ != bedGen_)
    {   // a clean BED: it starts on the grid
        if (ph != 0 || set != 0) run = false;
        else
        {
            duoGen_ = bedGen_;
            fresh = true;
            duoChord_ = 0; duoG_ = 0.0f; duoG0_ = duoG1_ = 0.0f; room_ = 0.0f;
            bedE().drama_ = clamp(get(kDrama) * 0.01f, 0.0f, 1.0f);
        }
    }
    Nebula* const b = run ? &bedE() : nullptr;
    for (Nebula* e : {&s, b})
    {
        if (e == nullptr) continue;
        if (e->stateLoadPending_.load(std::memory_order_relaxed) && e->stateLoadPending_.exchange(false, std::memory_order_acq_rel)) e->reset();   // a program or a preset
        e->duoKey_ = want;
        if (want) e->duoKeepKey(); else e->duoKeyOk_ = false;
        e->guard_.follow(guard_.level());
    }
    if (live_.faded() && !duoFd_ && b != nullptr) b->quiet(kHold, 0.0f);   // FADE OUT reached silence: both let go
    duoFd_ = live_.faded();

    bedMidiN_ = 0;
    if (b != nullptr && set == 0)
    {
        if (ph == 0) duoMode(*b, fresh);
        if (b->isBed_)
        {
            int c = clamp(getInt(kBedChord), 0, 8);   // the screen, a Q-Link, automation, the project
            const int mode = clamp(getInt(kBedFrom), 1, 3);
            leadVel_ = 90;
            if (mode == 3)
            {   // 1.75 Auto, on the grid
                if (c != duoChord_ && !fresh) leadTap_ = true;
                if (getBool(kNewChord) && getInt(kDuoBars) == nebduo::kTaps)
                {   // 1.81 Taps: NEW CHORD (the screen, PERFORM, a Q-Link) is a step of the progression, never armed
                    quiet(kNewChord, 0.0f); dispReq_ = true; leadNext_ = true;
                }
                if (ph == 0 && want)
                {
                    c = duoLead(ctx, c, leadTap_, fresh || mode != leadMode_, leadNext_);
                    leadTap_ = leadNext_ = false; leadMode_ = mode;
                }
            }
            else { leadMode_ = mode; leadTap_ = leadNext_ = false; }
            if (c != duoChord_) duoSend(c, leadVel_, 0);
            if (b->getBool(kHold) == b->vox_.holdLatched() && b->vox_.holdLatched() != (c != 0)) { b->vox_.latch(c != 0); b->quiet(kHold, c != 0 ? 1.0f : 0.0f); }
        }
        else leadMode_ = 0;
    }
    duoMidi(ctx, s, set == 0 ? b : nullptr, want);

    if (b != nullptr)
    {
        if (ph == 0)
        {
            b->bkRoot_ = clamp(s.getInt(kRoot), 0, 11); b->bkMask_ = duoScale(s.getInt(kScale));
            b->bkTuning_ = clamp(s.getInt(kTuning), 0, 2); b->bkPlanet_ = s.getInt(kPlanet);
            b->bkPedal_ = getBool(kPedal); b->bkOct_ = clamp(getInt(kBedOct), -1, 1);
            b->bkGlide_ = clamp(get(kBedGlide), 50.0f, 10000.0f);
            b->dramaT_ = clamp(get(kDrama) * 0.01f, 0.0f, 1.0f);
            // BED Sound (a pair, automation): at the next Quantize line; a glide while a chord sounds (Seamless, 2 s at
            // least). A sound chosen on the BED's own pages or in the MPC's list: BED Sound shows it.
            const int pr = clamp(getInt(kBedProg), 0, morph_.numPrograms() - 1), cur = bedProgCur_.load(std::memory_order_relaxed);
            bool wait = false;
            if (set == 0 && (pr != cur || pairNow_.load(std::memory_order_acquire)))
            {
                mpc::ProcessContext q = ctx;   // the line anywhere in this grid step, however short the piece
                q.numFrames = kFxTick;
                const bool now = pairNow_.exchange(false, std::memory_order_acq_rel);   // 1.75: a pair has waited already
                wait = !now && liveBarIn(q) > 0;
                if (!wait)
                {
                    b->progGo(pr, b->clock_);
                    b->soundSync(pr);
                    bedProgCur_.store(pr, std::memory_order_relaxed);
                }
            }
            else if (set == 0 && b->currentProgram() != cur)
            {
                bedProgCur_.store(b->currentProgram(), std::memory_order_relaxed);
                quiet(kBedProg, (float)b->currentProgram());
            }
            if (wait != duoWait_.load(std::memory_order_relaxed)) { duoWait_.store(wait, std::memory_order_relaxed); dispReq_ = true; }
            // Make Room: how much the SOLO plays (a drone HOLD keeps does not count).
            float lv = 0.0f;
            for (const auto& v : s.vox_)
                if (v.env.isActive() && !(v.held && !v.gate)) lv = std::max(lv, v.env.level() * v.vel);
            room_ += (lv > room_ ? roomAtk_ : roomRel_) * (clamp(lv, 0.0f, 1.0f) - room_);
            const float rm = clamp(get(kMakeRoom) * 0.01f, 0.0f, 1.0f) * room_;
            duoG0_ = duoG1_;
            if (set != 0)
            {   // SET AS BED: the old BED leaves
                const float was = setG_;
                setG_ = std::max(0.0f, setG_ - (float)kFxTick / (0.6f * sr_));
                duoG1_ = was > 0.0f ? duoG1_ * (setG_ * setG_) / (was * was) : 0.0f;
            }
            else
            {
                b->roomDark_ = rm;
                // The on / off fade: 50 ms in, 1.5 s out.
                const float step = (float)kFxTick / ((want ? 0.05f : 1.5f) * sr_);
                duoG_ = want ? std::min(1.0f, duoG_ + step) : std::max(0.0f, duoG_ - step);
                const float x = 2.0f * b->drama_ - 1.0f;
                duoG1_ = duoG_ <= 0.0f ? 0.0f
                       : duoG_ * duoG_ * dbToGain(clamp(get(kBedVol), -40.0f, 6.0f) + (x < 0.0f ? 5.0f : 3.0f) * x - 10.0f * rm);
            }
            b->bedTick();
        }
        std::memset(duoBuf_, 0, sizeof duoBuf_);
        float* outs[2] = {duoBuf_[0], duoBuf_[1]};
        mpc::ProcessContext bc = ctx;
        bc.outputs = outs; bc.numOutputs = 2; bc.inputs = nullptr; bc.numInputs = 0;
        bc.numFrames = n; bc.midi = bedMidi_; bc.numMidiEvents = bedMidiN_;
        b->bare_ = true; b->processBlock(bc); b->bare_ = false;
        const float d = (duoG1_ - duoG0_) * (1.0f / (float)kFxTick);
        for (int i = 0; i < n; ++i)
        {
            const float g = duoG0_ + d * (float)(ph + i + 1);
            duoBuf_[0][i] *= g; duoBuf_[1][i] *= g;
        }
    }
    s.bare_ = true; s.processBlock(ctx); s.bare_ = false;
    duoOut(ctx.outputs[0], ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0], n, b != nullptr);
    if (b != nullptr)
    {
        uint32_t a = 0xFFFFFFFFu, c = 0xFFFFFFFFu;   // the voicing, for the project
        for (int r = 0; r < kRoles; ++r)
        {
            const int vi = b->role_[r];
            const uint32_t nt = vi >= 0 ? (uint32_t)b->vox_[vi].note : 0xFFu;
            uint32_t& w = r < 4 ? a : c;
            const int sh = 8 * (r & 3);
            w = (w & ~(0xFFu << sh)) | (nt << sh);
        }
        duoPub_[0].store(a, std::memory_order_relaxed); duoPub_[1].store(c, std::memory_order_relaxed);
        if (!want && duoG_ <= 0.0f && duoG1_ <= 0.0f && (s.clock_ % (uint64_t)kFxTick) == 0)
            bedSt_.store(0, std::memory_order_release);   // silent: the BED rests (no CPU) until DUO comes back
    }
    duoDisplay(n);
}

// The one output stage.
inline void Nebula::duoOut(float* L, float* R, int n, bool mix)
{
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];
        if (mix) { l += duoBuf_[0][i]; r += duoBuf_[1][i]; }
        if (live_.outRuns()) live_.outSample(l, r);
        effects_.limit(l, r);
        L[i] = softClip(l);
        if (R != L) R[i] = softClip(r);
    }
    if (live_.outRuns()) liveOutEnd();
}

// ---- 1.75 Auto, pairs (NebulaDuoLead.h) ---------------------------------------------------------------------------
// Once per grid step while the BED runs: the chord it should play. chord = the one set now, tap = by the player.
inline int Nebula::duoLead(const mpc::ProcessContext& ctx, int chord, bool tap, bool fresh, bool next)
{
    const mpc::Transport& t = ctx.transport;
    const bool playing = t.valid && t.playing && t.ppqValid;
    const double bpm = t.valid && t.tempoValid && t.bpm > 1.0 ? t.bpm : 120.0;
    const int num = t.timeSigNumerator > 0 ? t.timeSigNumerator : 4, den = t.timeSigDenominator > 0 ? t.timeSigDenominator : 4;
    const double bar = (double)num * 4.0 / (double)den, barSec = bar * 60.0 / bpm, dt = (double)kFxTick / (double)sr_;
    // 5 ms early: a host that loops to just before the line still lands on its chord.
    const nebduo::AutoWalk::In in{clamp(getInt(kDuoProg), 0, nebduo::kNumProgressions - 1), nebduo::kBarsOf[clamp(getInt(kDuoBars), 0, 3)], playing,
                                  (t.ppqPos + 0.005 * bpm / 60.0) / bar, dt / barSec, getInt(kDuoBars) == nebduo::kTaps, next};
    const int c = duoAuto_.tick(in, chord, tap, fresh);
    if (c != chord) leadVel_ = duoAuto_.strong() ? 112 : 88;
    return c;
}

inline void Nebula::pairInit()
{
    for (int p = 0; p < nebduo::kNumPairs; ++p)
        for (size_t i = 0; i < progs_.names().size(); ++i)
        {
            if (progs_.names()[i] == nebduo::kPairs[p].solo) pairSolo_[p] = (int)i;
            if (progs_.names()[i] == nebduo::kPairs[p].bed) pairBed_[p] = (int)i;
        }
}

// A ready-made pair: both sounds, the key, who leads, the feel; DUO on. Audio thread, outer instance.
inline void Nebula::pairGo(int p, uint64_t start)
{
    if (p < 0 || p >= nebduo::kNumPairs || setSt_.load(std::memory_order_relaxed) != 0) return;
    const nebduo::Pair& a = nebduo::kPairs[p];
    Nebula& s = soloE();
    s.quiet(kRoot, (float)a.root); s.quiet(kScale, (float)a.scale);
    quiet(kDuoChords, (float)a.lead); quiet(kBedFrom, (float)(a.lead + 1)); quiet(kDuoProg, (float)a.prog); quiet(kDuoBars, (float)a.bars);
    quiet(kPedal, a.pedal ? 1.0f : 0.0f); quiet(kBedGlide, a.glide); quiet(kDrama, a.drama);
    quiet(kMakeRoom, a.room); quiet(kBedVol, a.vol); quiet(kBedOct, (float)a.oct);
    quiet(kBedProg, (float)pairBed_[p]);
    quiet(kBedChord, (float)(a.lead == 2 ? nebduo::chordAt(a.prog, 0) : 1));
    quiet(kDuoPair, (float)(p + 1));
    quiet(kDuo, 1.0f);
    leadMode_ = -1;      // Auto starts from its first chord
    pairNow_.store(true, std::memory_order_release);
    s.duoKey_ = true;    // the SOLO's program leaves the key alone
    s.duoKeepKey();
    s.progGo(pairSolo_[p], start);
    s.live_.setSoundShown(pairSolo_[p]);
    s.soundView(std::max(0, s.live_.soundType(s.sndShown())));
}

// Another sound in either place: it is no longer that pair.
inline void Nebula::pairCheck()
{
    const int p = clamp(getInt(kDuoPair), 0, nebduo::kNumPairs);
    if (p > 0 && (soloE().currentProgram() != pairSolo_[p - 1] || getInt(kBedProg) != pairBed_[p - 1])) { quiet(kDuoPair, 0.0f); dispReq_ = true; }
}

// ---- audio thread, the BED ----------------------------------------------------------------------------------------
inline bool Nebula::bedSounds() const
{
    for (const auto& v : vox_) if (v.env.isActive()) return true;
    return false;
}

inline void Nebula::bedEvent(const mpc::MidiEvent& ev)
{
    if (ev.data[0] != 0xF4 || !isBed_) return;
    bedChord_ = clamp((int)ev.data[1], 0, 8);
    bloomT_ = bedChord_ != 0 ? 0.35f + 0.65f * (float)ev.data[2] / 127.0f : 0.0f;
    bedVoices(true);
}

// On the 128 grid: Drama glides (~0.3 s); the chord follows a change of the key, Pedal, BED Octave or Drama's notes.
inline void Nebula::bedTick()
{
    drama_ += (1.0f - std::exp(-(float)kFxTick / (0.3f * sr_))) * (dramaT_ - drama_);
    if (std::fabs(dramaT_ - drama_) < 1.0e-4f) drama_ = dramaT_;
    if (bloomT_ > 0.0f)
    {   // a new chord opens the sound (~0.4 s), then it settles (~3 s)
        bloom_ += (float)kFxTick / (0.15f * sr_) * (bloomT_ - bloom_);
        if (bloom_ >= 0.9f * bloomT_) bloomT_ = 0.0f;
    }
    else if (bloom_ > 0.0f) { bloom_ *= std::exp(-(float)kFxTick / (1.2f * sr_)); if (bloom_ < 1.0e-4f) bloom_ = 0.0f; }
    int up = bedUp_;
    if (up < 1 && drama_ >= 0.60f) up = 1;
    if (up < 2 && drama_ >= 0.85f) up = 2;
    if (up > 1 && drama_ < 0.80f) up = 1;
    if (up > 0 && drama_ < 0.55f) up = 0;
    bedUp_ = up;
    const uint32_t sig = (uint32_t)bkMask_ | ((uint32_t)bkRoot_ << 12) | ((uint32_t)bkPedal_ << 16) | ((uint32_t)(bkOct_ + 1) << 17)
                       | ((uint32_t)bedUp_ << 19) | ((uint32_t)std::min(guard_.level(), 3) << 21) | 0x80000000u;
    if (sig != bedSig_) { bedSig_ = sig; if (isBed_ && bedChord_ != 0) bedVoices(false); }
}

// The note with pitch class pc nearest to `at` inside lo..hi (an octave or more).
static inline int nebNearest(int pc, float at, int lo, int hi)
{
    int best = -1;
    for (int k = lo; k <= hi; ++k)
        if (Harmony::pc(k) == pc && (best < 0 || std::fabs((float)k - at) < std::fabs((float)best - at))) best = k;
    return best < 0 ? lo : best;
}

// Move (or start) the voice of a role to a note; -1 lets it go.
inline void Nebula::bedSet(int r, int note, bool hit)
{
    int vi = role_[r];
    if (vi >= 0 && !vox_[vi].env.isActive()) vi = role_[r] = -1;   // a program without sustain: it has died away
    if (note < 0)
    {
        if (vi >= 0) releaseVoice(vox_[vi], false);
        role_[r] = -1;
        return;
    }
    if (vi >= 0)
    {
        Voice& v = vox_[vi];
        if (v.note != note)
        {
            v.gl += 100.0f * (float)(v.note - note);
            v.glFrom = v.gl; v.glT = 0.0f;
            v.glLen = std::max(1.0f, bkGlide_ * (0.88f + 0.06f * (float)((r * 2) % 5)) * 0.001f * sr_ / (float)kChunk);
            v.note = note; v.baseHz = midiToHz((float)note);
        }
        if (hit)
        {
            if (vc_.fenvAmt != 0.0f) v.fenvStage = 0;           // the filter envelope speaks again with the chord
            if (vc_.ampSus < 0.5f) v.env.noteOn();              // a plucked program plays the new chord
        }
        return;
    }
    // A free voice, else the quietest one that is letting go.
    int best = -1;
    float lv = 1.0e9f;
    for (int i = 0; i < kMaxVoices; ++i)
    {
        bool used = false;
        for (int q : role_) used = used || q == i;
        if (used) continue;
        const float l = vox_[i].env.isActive() ? vox_[i].env.level() + 1.0f : 0.0f;
        if (l < lv) { lv = l; best = i; }
    }
    if (best < 0) return;
    role_[r] = best;
    Voice& v = vox_[best];
    v.gl = v.glFrom = v.glLen = v.glT = 0.0f;
    v.role = r; v.vibNote = note;
    bedAlloc_ = best;
    startVoice(note, 100, false);
    bedAlloc_ = -1;
    static const float kVel[kRoles] = {0.62f, 0.52f, 0.50f, 0.50f, 0.36f, 0.30f};
    v.vel = kVel[r];
    v.oc1 = bedOscSnap(note, getInt(kOsc1Semi)); v.oc2 = bedOscSnap(note, getInt(kOsc2Semi));
}

// An oscillator tuned away from its note (Osc Semi) plays the nearest note of the chord: the cents to add.
inline float Nebula::bedOscSnap(int note, int semi) const
{
    if (semi % 12 == 0 || bedMask_ == 0) return 0.0f;
    return 100.0f * (float)(Harmony::snap(note, semi, bedMask_, bkRoot_) - semi);
}

// The chord bedChord_ in the key: every role to its note. hit = a chord was played (not a change of the key).
inline void Nebula::bedVoices(bool hit)
{
    if (bedChord_ == 0)
    {
        for (int r = 0; r < kRoles; ++r) bedSet(r, -1, false);
        return;
    }
    int rel[4];
    duoChordPcs(bkMask_, bedChord_, rel);
    bedMask_ = (uint16_t)((1u << rel[0]) | (1u << rel[1]) | (1u << rel[2]));
    int pc[4];
    for (int k = 0; k < 4; ++k) pc[k] = rel[k] < 0 ? -1 : Harmony::pc(rel[k] + bkRoot_);
    const int sh = 12 * bkOct_;
    auto now = [&](int r) { return role_[r] >= 0 ? vox_[role_[r]].note : -1; };
    const bool fresh = now(1) < 0 || now(2) < 0 || now(3) < 0;
    int to[kRoles] = {-1, -1, -1, -1, -1, -1};

    // A saved project's voicing comes back as it was (only if it is this chord).
    bool saved = fresh && bedSaved_[1] != 0xFF;
    for (int r = 1; r <= 3 && saved; ++r) saved = bedSaved_[r] < 128 && ((bedMask_ >> Harmony::pc((int)bedSaved_[r] - bkRoot_)) & 1);
    if (saved) saved = bedSaved_[0] < 128 && Harmony::pc((int)bedSaved_[0]) == (bkPedal_ ? bkRoot_ : pc[0]);

    const int bassPc = bkPedal_ ? bkRoot_ : pc[0];
    to[0] = saved ? bedSaved_[0]
          : now(0) >= 0 ? nebNearest(bassPc, 0.6f * (float)now(0) + 0.4f * (float)(40 + sh), 33 + sh, 47 + sh) : nebNearest(bassPc, 41.0f + (float)sh, 35 + sh, 46 + sh);
    if (saved) for (int r = 1; r <= 3; ++r) to[r] = bedSaved_[r];
    else
    {
        static const int kPerm[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
        static const int kStart[3] = {53, 58, 63};
        float from[3];
        for (int r = 0; r < 3; ++r) from[r] = (float)(fresh ? kStart[r] + sh : now(r + 1));
        const int lo = 49 + sh, hi = 71 + sh;   // above 68 only when nothing near fits
        float best = 1.0e9f;
        for (int alt = 0; alt < (bedChord_ == 8 ? 2 : 1); ++alt)   // Open doubles the root or the fifth, whichever is nearer
        for (const auto& p : kPerm)
            for (int o = 0; o < 8; ++o)
            {
                const int pt[3] = {pc[0], alt ? pc[2] : pc[1], pc[2]};
                int q[3];
                bool ok = true;
                for (int r = 0; r < 3 && ok; ++r)
                {
                    q[r] = lo + Harmony::pc(pt[p[r]] - lo) + ((o >> r) & 1 ? 12 : 0);
                    ok = q[r] <= hi;
                }
                if (!ok) continue;
                const int a = std::min(q[0], std::min(q[1], q[2])), c = std::max(q[0], std::max(q[1], q[2])), m = q[0] + q[1] + q[2] - a - c;
                if (a == m || m == c) continue;
                float cost = 0.0f;
                for (int r = 0; r < 3; ++r) { const float d = std::fabs((float)q[r] - from[r]); cost += d + 0.04f * d * d; }
                if (m - a < 3) cost += 3.0f;   // close seconds sound muddy down here
                if (c - m < 3) cost += 2.0f;
                if (c > 68 + sh) cost += 4.0f * (float)(c - 68 - sh);
                if (c - a > 14) cost += 1.5f * (float)(c - a - 14);
                cost += 0.35f * std::fabs((float)(q[0] + q[1] + q[2]) / 3.0f - 58.0f - (float)sh);
                if (cost < best) { best = cost; for (int r = 0; r < 3; ++r) to[r + 1] = q[r]; }
            }
    }
    for (uint8_t& s : bedSaved_) s = 0xFF;   // used once
    // Drama's notes on top (fewer when the CPU Guard thins).
    const int topN = std::max(to[1], std::max(to[2], to[3]));
    const int up = std::max(0, bedUp_ - guard_.level());
    to[4] = up >= 1 && pc[3] >= 0 ? nebNearest(pc[3], now(4) >= 0 ? (float)now(4) : 68.0f + (float)sh, std::max(62 + sh, topN + 1), std::max(62 + sh, topN + 1) + 12) : -1;
    const int fifth = Harmony::pc(rel[2] - rel[0]) == 7 ? pc[2] : pc[0];
    if (up >= 2)
    {
        const float at = now(5) >= 0 ? (float)now(5) : 77.0f + (float)sh;
        const int a = nebNearest(pc[0], at, 71 + sh, 83 + sh), b = nebNearest(fifth, at, 71 + sh, 83 + sh);
        to[5] = std::fabs((float)a - at) <= std::fabs((float)b - at) ? a : b;
    }
    else to[5] = -1;
    for (int r = 0; r < kRoles; ++r) bedSet(r, to[r], hit);
}

// Once per control tick and voice: the pitch glide of a chord change, the oscillators' snap.
inline void Nebula::bedGlide(Voice& v)
{
    if (v.glLen > 0.0f)
    {
        v.glT += 1.0f;
        if (v.glT >= v.glLen) { v.gl = v.glFrom = v.glLen = v.glT = 0.0f; }
        else { const float p = v.glT / v.glLen; v.gl = v.glFrom * (1.0f - p * p * (3.0f - 2.0f * p)); }
    }
    const float a = std::min(1.0f, 3.0f * (float)kChunk / (bkGlide_ * 0.001f * sr_));
    v.oc1 += a * (bedOscSnap(v.note, getInt(kOsc1Semi)) - v.oc1);
    v.oc2 += a * (bedOscSnap(v.note, getInt(kOsc2Semi)) - v.oc2);
}

// Drama, the bloom of a new chord and Make Room's darkening, added to the mod matrix (modTick()).
inline void Nebula::bedMod(float* raw) const
{
    const float x = 2.0f * drama_ - 1.0f, up = std::max(0.0f, x), dn = std::min(0.0f, x);
    raw[Move::kCutoff] += 0.42f * dn + 0.30f * up + 0.28f * bloom_ * drama_ - 0.12f * roomDark_;
    raw[Move::kWidth] += 0.45f * dn + 0.35f * up;
    raw[Move::kRevSend] += -0.35f * dn + 0.25f * up;
    raw[Move::kShimmer] += 0.25f * up;
    raw[Move::kDetune] += 0.25f * up;
    raw[kModGain] += 0.10f * bloom_ * drama_;
}

// ---- value texts (UI thread) -------------------------------------------------------------------------------------
inline std::string Nebula::chordName(int c) const
{
    const Nebula& s = view_.load(std::memory_order_acquire) & kSoloTwo ? *two_ : *this;
    static const char* const kN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    int rel[4];
    duoChordPcs(duoScale(s.getInt(kScale)), c, rel);
    const std::string r = kN[Harmony::pc(rel[0] + s.getInt(kRoot))];
    if (c == 8) return r + "5";
    const int t = Harmony::pc(rel[1] - rel[0]), f = Harmony::pc(rel[2] - rel[0]);
    return r + (t == 3 ? "m" : "") + (f == 10 ? "7" : "");
}

// ---- value texts of DUO's parameters (UI thread; Nebula::liveText() asks the LiveEngine first) ----------
inline bool Nebula::duoText(int index, float plain, std::string& out)
{
    char b[32];
    auto secs = [&](float s) {
        if (s < 9.95f) std::snprintf(b, sizeof b, "%.1f s", s);
        else if (s < 100.0f) std::snprintf(b, sizeof b, "%.0f s", s);
        else std::snprintf(b, sizeof b, "%d:%02d", (int)s / 60, (int)s % 60);
        return std::string(b);
    };
    const int iv = (int)std::lround(plain);
    switch (index)
    {
        case kDuo:
        {
            const int st = bedSt_.load(std::memory_order_relaxed);
            out = plain < 0.5f ? "Off" : st == 3 ? "No RAM" : st == 1 ? "Loading" : "On";
            return true;
        }
        case kDuoChords:
        {
            static const char* const kT[4] = {"Left: low keys", "Pads: 8 notes", "Auto: in bars", "Pads: 8 notes"};   // Follow rests
            out = kT[clamp(iv, 0, 3)];
            return true;
        }
        case kBedFrom:
        {
            static const char* const kT[4] = {"Played: yours", "Left: low keys", "Pads: 8 notes", "Auto: in bars"};
            out = kT[clamp(iv, 0, 3)];
            return true;
        }
        case kSetBed:
        {
            static const char* const kT[6] = {"Hold + tap", "Hold a chord", "This is the BED", "BED is set", "Wait...", "No RAM"};
            out = kT[clamp(msg_.load(std::memory_order_relaxed), 0, 5)];
            return true;
        }
        case kEdit: out = plain >= 0.5f ? "BED" : "SOLO"; return true;
        case kNewChord:   // 1.81: with Auto and Chord Bars Taps a tap moves the progression on
            out = getInt(kBedFrom) == 3 && getInt(kDuoBars) == nebduo::kTaps ? "Next chord" : plain >= 0.5f ? "Play a chord" : "Tap + play";
            return true;
        case kChordPad:   // 1.79: the note that taps NEW CHORD (MPC names: 60 = C3, like DUO Split)
        {
            if (iv < 0) { out = "Off"; return true; }
            static const char* const kN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            out = std::string(kN[iv % 12]) + std::to_string(iv / 12 - 2) + " (" + std::to_string(iv) + ")";
            return true;
        }
        case kDuoPair:
            out = (live_.barShown() & 8) && iv > 0 && iv == getInt(kDuoPair) ? "Next bar" : "";
            return !out.empty();
        case kDuoSplit:
        {
            static const char* const kN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            out = std::string(kN[iv % 12]) + std::to_string(iv / 12 - 2) + " up: solo";
            return true;
        }
        case kBedChord:
            if (iv < 1) out = "Off";
            else if (!getBool(kDuo)) return false;
            else out = chordName(clamp(iv, 1, 8));
            return true;
        case kBedGlide: out = secs(plain * 0.001f); return true;
        case kDrama:
            std::snprintf(b, sizeof b, "%s %.0f%%", plain < 20.0f ? "Buried" : plain < 45.0f ? "Dark" : plain <= 55.0f ? "Natural" : plain < 80.0f ? "Open" : "Epic", plain);
            out = b;
            return true;
        case kMakeRoom:
            if (plain < 0.5f) { out = "Off"; return true; }
            std::snprintf(b, sizeof b, "%s -%.0f dB", plain < 35.0f ? "Soft" : plain < 70.0f ? "Back" : "Far", plain * 0.1f);
            out = b;
            return true;
        case kBedVol:
            std::snprintf(b, sizeof b, "%.1f dB", plain);
            out = b;
            return true;
        case kBedOct: out = iv < 0 ? "Low" : iv > 0 ? "High" : "Normal"; return true;
        case kBedProg:
        {
            const int pr = clamp(iv, 0, (int)progs_.names().size() - 1);
            const char* l = live_.soundLabel(pr);
            out = l[0] ? std::string(l) : progs_.names()[(size_t)pr];
            return true;
        }
        default: return false;   // choices: their names
    }
}
