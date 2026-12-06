// Nebula - 1.74 DUO: two engines in one plugin. SOLO (the Nebula you play) and BED, a second complete Nebula with a
// factory program of its own that holds a chord of the key under the solo.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header: Nebula.cpp includes it after the
// class definition.
//
// The outer instance owns the BED (bed_, made with Nebula(true): it has no BED, no looper, no MIDI of its own).
// Life of the BED (bedSt_): 0 off, 1 asked for, 2 ready, 3 no memory. The audio thread only asks (0 -> 1) and stops
// (2 -> 0); the looper's worker thread (or prepare() / a state load, with DUO on) makes it, cleans it and answers 2.
// In state 2 the audio thread alone touches it. Nothing is allocated, locked or parsed while playing.
//
// While DUO runs, processMorph() cuts every block on the absolute 128-sample grid and hands the pieces to duoPiece():
// the chord notes go to the BED (the rest to the SOLO), the BED renders the piece, its level (BED Volume x Drama x Make
// Room x the on / off fade, ramped from grid point to grid point) is applied, and the SOLO adds it after its Master, so
// FADE OUT, Safety, the limiter and the soft clip work on the sum: one safe output. DUO off: one atomic load and one
// parameter read per block, the 1.73 output bit for bit.
//
// The chord. Roles 0 bass (the tonic with Pedal, else the chord's root), 1..3 the triad, 4 a colour tone (ninth or
// seventh) and 5 a high root or fifth as Drama grows. A new chord moves each voice to the nearest note that fits (a
// common tone stays where it is) and the pitch glides there: no note restarts, so nothing clicks. The diminished chord
// of a key plays its seventh instead of the fifth. Every layer of the BED's program (Drone Voices, Osc semitones,
// stars, water notes) is kept on the notes of the chord.
#pragma once

// ---- life of the BED ----------------------------------------------------------------------------------------
inline Nebula::~Nebula()
{
    looper_.stopWorker();   // its thread may be making the BED
    delete bed_;
}

// bedM_ held; never the audio thread. A clean BED at bedRate_ with the program of BED Sound.
inline void Nebula::bedBuild()
{
    if (isBed_ || bedRate_ <= 0.0 || bedSt_.load(std::memory_order_acquire) == 2) return;
    int st = 3;
    try
    {
        if (bed_ == nullptr)
        {
            bed_ = new Nebula(true);
            bed_->texShare_ = &texBank_;
        }
        const int pr = clamp(getInt(kBedProg), 0, numPrograms() - 1);
        bed_->setProgram(pr);
        bed_->quiet(kQuality, get(kQuality));
        bed_->quiet(kFreezeMode, get(kFreezeMode));
        for (int& r : bed_->role_) r = -1;
        std::memcpy(bed_->bedSaved_, bedLoad_, sizeof bedLoad_);
        bed_->bedChord_ = 0; bed_->bloom_ = bed_->bloomT_ = 0.0f; bed_->bedSig_ = 0; bed_->bedMask_ = 0; bed_->bedUp_ = 0;
        if (bed_->bedRate_ != bedRate_) { bed_->bedRate_ = bedRate_; bed_->prepare(bedRate_, kFxTick); }
        else { bed_->hardResetPending_ = true; bed_->reset(); }
        bedProgCur_ = pr;
        ++bedGen_;
        st = 2;
    }
    catch (...) { st = 3; }
    bedSt_.store(st, std::memory_order_release);
}

// The looper's worker thread.
inline void Nebula::bedJob(void* self)
{
    Nebula& n = *static_cast<Nebula*>(self);
    std::lock_guard<std::mutex> lk(n.bedM_);
    if (n.bedSt_.load(std::memory_order_acquire) != 1) return;
    std::memset(n.bedLoad_, 0xFF, sizeof n.bedLoad_);   // DUO switched on by hand: a fresh voicing
    n.bedBuild();
}

// End of prepare() (processing stopped).
inline void Nebula::duoPrepare()
{
    std::lock_guard<std::mutex> lk(bedM_);
    bedRate_ = (double)sr_;
    bedSt_.store(0, std::memory_order_release);
    roomAtk_ = 1.0f - std::exp(-(float)kFxTick / (0.15f * sr_));
    roomRel_ = 1.0f - std::exp(-(float)kFxTick / (1.2f * sr_));
    if (getBool(kDuo)) bedBuild();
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
inline int Nebula::duoDegree(int note) const
{
    const uint16_t m = duoScale(getInt(kScale));
    const int rel = Harmony::pc(note - getInt(kRoot));
    int d = 0;
    for (int k = 0; k <= rel; ++k) d += (m >> k) & 1;
    return clamp(d, 1, 7);
}

// ---- audio thread, outer instance -------------------------------------------------------------------------------
// The four key parameters as they are, unless a program or a project is being written right now (see reset()).
inline void Nebula::duoKeepKey()
{
    const int w = writeRun_.load(std::memory_order_relaxed);
    if (w > 1 && w != kQuality) return;
    for (int k = 0; k < 4; ++k) duoKeyN_[k] = getNormalised(kDuoKey[k]);
    duoKeyOk_ = true;
}

inline void Nebula::duoSend(int chord, int vel, int at)
{
    if (bedMidiN_ >= kMaxMidiEvents) return;
    mpc::MidiEvent& e = bedMidi_[bedMidiN_++];
    e.sampleOffset = at; e.size = 3;
    e.data[0] = 0xF4; e.data[1] = (uint8_t)chord; e.data[2] = (uint8_t)clamp(vel, 1, 127);
    duoChord_ = chord;
    if (getInt(kBedChord) != chord) { quiet(kBedChord, (float)chord); dispReq_ = true; }
}

// One note or poly-pressure event: true = it belongs to the BED (a chord, or the release of one).
inline bool Nebula::duoTakes(const mpc::MidiEvent& ev, bool ready)
{
    const bool on = ev.isNoteOn(), off = ev.isNoteOff();
    if (!on && !off && ev.status() != 0xA0) return false;
    const int n = ev.data[1] & 0x7F, pb = padBaseNow();
    if (!on && keyDown_[n]) return false;   // the SOLO holds this key (played before DUO, the split or the mode changed)
    int chord = 0;
    const int mode = getInt(kDuoChords);
    if (mode != 0)
    {   // 1.75: Auto and Follow leave every key to the SOLO; with Pad Notes on, its chord notes are taps
        if (mode > 1 && pb < 0) return false;
        const int k = n - (pb >= 0 ? pb + 8 : 36);
        if (k < 0 || k > 7) return false;
        chord = k + 1;
    }
    else
    {
        if (pb >= 0 && n >= pb && n < pb + 28) return false;   // Pad Notes keep their notes
        if (flySrc_ != 0 && n == flyNote_) return false;       // so does the Flyby trigger
        if (n >= getInt(kDuoSplit)) return false;
        chord = duoDegree(n);
    }
    if (on) duoLast_ = chord;
    if (on && ready) { if (chord != duoChord_) duoFollow_.changed(duoChord_); duoSend(chord, ev.velocity(), ev.sampleOffset); leadTap_ = true; }
    return true;
}

inline void Nebula::duoPiece(mpc::ProcessContext& ctx)
{
    const bool want = getBool(kDuo);
    const int n = ctx.numFrames, ph = (int)(clock_ % (uint64_t)kFxTick);
    int st = bedSt_.load(std::memory_order_acquire);
    if (want && st == 0)
    {
        int z = 0;
        if (bedSt_.compare_exchange_strong(z, 1, std::memory_order_acq_rel)) looper_.requestJob();
    }
    if (!want && st == 3) bedSt_.store(0, std::memory_order_release);
    if (st != duoShown_) { duoShown_ = st; dispReq_ = true; }
    duoKey_ = want;
    if (want) duoKeepKey(); else duoKeyOk_ = false;

    const bool rel = getBool(kReleaseBtn);
    const bool letGo = rel != duoRel_ || (fdDone_ && !duoFd_);   // RELEASE, or FADE OUT reached silence
    duoRel_ = rel; duoFd_ = fdDone_;

    bool run = st == 2, fresh = false;
    if (run && duoGen_ != bedGen_)
    {   // a clean BED: it starts on the grid, with the chord that is set
        if (ph != 0) run = false;
        else
        {
            duoGen_ = bedGen_;
            fresh = true;
            duoChord_ = 0; duoG_ = 0.0f; duoG0_ = duoG1_ = 0.0f; room_ = 0.0f;
            bed_->drama_ = clamp(get(kDrama) * 0.01f, 0.0f, 1.0f);
        }
    }
    bedMidiN_ = 0;
    if (letGo && getInt(kBedChord) != 0) { quiet(kBedChord, 0.0f); dispReq_ = true; }
    if (run)
    {
        int c = clamp(getInt(kBedChord), 0, 8);   // the screen, a Q-Link, automation, the project
        const int mode = clamp(getInt(kDuoChords), 0, 3);
        if (mode >= 2)
        {   // 1.75 Auto / Follow, on the grid
            if (c != duoChord_ && !fresh) { leadTap_ = true; duoFollow_.changed(duoChord_); }
            leadVel_ = 90;
            if (ph == 0 && want) { c = duoLead(ctx, c, leadTap_, fresh || mode != leadMode_); leadTap_ = false; leadMode_ = mode; }
        }
        else { leadMode_ = mode; leadTap_ = false; }
        if (c != duoChord_) duoSend(c, leadVel_, 0);
    }
    // The chord notes leave the SOLO's MIDI (in place: subMidi_).
    if (want)
    {
        int k = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
            if (!duoTakes(ctx.midi[e], run))
            {
                if (ctx.midi[e].isNoteOn()) duoFollow_.noteOn(ctx.midi[e].data[1] & 0x7F);   // 1.75: the melody
                if (k != e) subMidi_[k] = ctx.midi[e];
                ++k;
            }
            else if (!run && ctx.midi[e].isNoteOn())
            {   // the BED is still being made: the chord waits for it
                quiet(kBedChord, (float)duoLast_);
                dispReq_ = true;
            }
        ctx.numMidiEvents = k;
    }
    duoMix_ = false;
    if (run)
    {
        Nebula& b = *bed_;
        if (ph == 0)
        {
            if (b.getNormalised(kQuality) != getNormalised(kQuality)) b.values_[kQuality]->store(getNormalised(kQuality), std::memory_order_relaxed);
            if (b.getNormalised(kFreezeMode) != getNormalised(kFreezeMode)) b.values_[kFreezeMode]->store(getNormalised(kFreezeMode), std::memory_order_relaxed);
            b.guardLevel_ = guardLevel_;
            b.bkRoot_ = clamp(getInt(kRoot), 0, 11); b.bkMask_ = duoScale(getInt(kScale));
            b.bkTuning_ = clamp(getInt(kTuning), 0, 2); b.bkPlanet_ = getInt(kPlanet);
            b.bkPedal_ = getBool(kPedal); b.bkOct_ = clamp(getInt(kBedOct), -1, 1);
            b.bkGlide_ = clamp(get(kBedGlide), 50.0f, 10000.0f);
            b.dramaT_ = clamp(get(kDrama) * 0.01f, 0.0f, 1.0f);
            // BED Sound: at the next Quantize line; a glide while a chord sounds (Seamless, 2 s at least).
            const int pr = clamp(getInt(kBedProg), 0, morph_.numPrograms() - 1);
            bool wait = false;
            if (pr != bedProgCur_)
            {
                mpc::ProcessContext q = ctx;   // the line anywhere in this grid step, however short the piece
                q.numFrames = kFxTick;
                wait = liveBarIn(q) > 0 && !pairNow_;   // 1.75: a pair has waited already
                if (!wait)
                {
                    b.quiet(kSeamless, b.bedSounds() ? std::max(2.0f, get(kSeamless)) : 0.0f);
                    b.progGo(pr, b.clock_);
                    b.quiet(kSeamless, 0.0f);
                    bedProgCur_ = pr;
                }
            }
            pairNow_ = false;
            if (wait != duoWait_.load(std::memory_order_relaxed)) { duoWait_.store(wait, std::memory_order_relaxed); dispReq_ = true; }
            // Make Room: how much the SOLO plays (a drone HOLD keeps does not count).
            float s = 0.0f;
            for (const auto& v : voices_)
                if (v.env.isActive() && !(v.held && !v.gate)) s = std::max(s, v.env.level() * v.vel);
            room_ += (s > room_ ? roomAtk_ : roomRel_) * (clamp(s, 0.0f, 1.0f) - room_);
            const float rm = clamp(get(kMakeRoom) * 0.01f, 0.0f, 1.0f) * room_;
            b.roomDark_ = rm;
            // The on / off fade: 50 ms in, 1.5 s out.
            const float step = (float)kFxTick / ((want ? 0.05f : 1.5f) * sr_);
            duoG_ = want ? std::min(1.0f, duoG_ + step) : std::max(0.0f, duoG_ - step);
            const float x = 2.0f * b.drama_ - 1.0f;
            duoG0_ = duoG1_;
            duoG1_ = duoG_ <= 0.0f ? 0.0f
                   : duoG_ * duoG_ * dbToGain(clamp(get(kBedVol), -40.0f, 6.0f) + (x < 0.0f ? 5.0f : 3.0f) * x - 10.0f * rm);
            b.bedTick();
        }
        std::memset(duoBuf_, 0, sizeof duoBuf_);
        float* outs[2] = {duoBuf_[0], duoBuf_[1]};
        mpc::ProcessContext bc = ctx;
        bc.outputs = outs; bc.numOutputs = 2; bc.inputs = nullptr; bc.numInputs = 0;
        bc.numFrames = n; bc.midi = bedMidi_; bc.numMidiEvents = bedMidiN_;
        b.processBlock(bc);
        const float d = (duoG1_ - duoG0_) * (1.0f / (float)kFxTick);
        for (int i = 0; i < n; ++i)
        {
            const float g = duoG0_ + d * (float)(ph + i + 1);
            duoBuf_[0][i] *= g; duoBuf_[1][i] *= g;
        }
        duoMix_ = true;
    }
    processBlock(ctx);
    duoMix_ = false;
    if (run)
    {
        uint32_t a = 0xFFFFFFFFu, c = 0xFFFFFFFFu;   // the voicing, for the project
        for (int r = 0; r < kRoles; ++r)
        {
            const int vi = bed_->role_[r];
            const uint32_t nt = vi >= 0 ? (uint32_t)bed_->voices_[vi].note : 0xFFu;
            uint32_t& w = r < 4 ? a : c;
            const int sh = 8 * (r & 3);
            w = (w & ~(0xFFu << sh)) | (nt << sh);
        }
        duoPub_[0].store(a, std::memory_order_relaxed); duoPub_[1].store(c, std::memory_order_relaxed);
        if (!want && duoG_ <= 0.0f && duoG1_ <= 0.0f && (clock_ % (uint64_t)kFxTick) == 0)
            bedSt_.store(0, std::memory_order_release);   // silent: the BED rests (no CPU) until DUO comes back
    }
}

// ---- 1.75 Auto, Follow, pairs (NebulaDuoLead.h) -------------------------------------------------------------------
// Once per grid step while the BED runs: the chord it should play. chord = the one set now, tap = by the player.
inline int Nebula::duoLead(const mpc::ProcessContext& ctx, int chord, bool tap, bool fresh)
{
    const mpc::Transport& t = ctx.transport;
    const bool playing = t.valid && t.playing && t.ppqValid;
    const double bpm = t.valid && t.tempoValid && t.bpm > 1.0 ? t.bpm : 120.0;
    const int num = t.timeSigNumerator > 0 ? t.timeSigNumerator : 4, den = t.timeSigDenominator > 0 ? t.timeSigDenominator : 4;
    const double bar = (double)num * 4.0 / (double)den, barSec = bar * 60.0 / bpm, dt = (double)kFxTick / (double)sr_;
    const int bars = nebduo::kBarsOf[clamp(getInt(kDuoBars), 0, 3)];
    const bool start = playing && !leadPlay_;
    leadPlay_ = playing;
    if (getInt(kDuoChords) == 2)
    {
        // 5 ms early: a host that loops to just before the line still lands on its chord.
        const nebduo::AutoWalk::In in{clamp(getInt(kDuoProg), 0, nebduo::kNumProgressions - 1), bars, playing, (t.ppqPos + 0.005 * bpm / 60.0) / bar, dt / barSec};
        const int c = duoAuto_.tick(in, chord, tap, fresh);
        if (c != chord) leadVel_ = duoAuto_.strong() ? 112 : 88;
        return c;
    }
    if (fresh) duoFollow_.clear();
    const auto down = [this](int n)
    {
        const int pb = padBaseNow();
        return keyDown_[n] && !(pb >= 0 && n >= pb && n < pb + 28) && !(flySrc_ != 0 && n == flyNote_);
    };
    duoFollow_.prune(down);
    if (chord == 0) return start ? 1 : 0;
    const uint16_t mask = duoScale(getInt(kScale));
    int pcs[8][3];
    for (int c = 1; c <= 8; ++c)
    {
        int rel[4];
        duoChordPcs(mask, c, rel);
        for (int k = 0; k < 3; ++k) pcs[c - 1][k] = rel[k];
    }
    const double at = t.ppqPos / bar;
    const nebduo::Follow::In in{dt, (double)bars * barSec, playing, (at - std::floor(at)) * barSec};
    const int c = duoFollow_.tick(in, chord, pcs, clamp(getInt(kRoot), 0, 11));
    if (c != chord) { duoFollow_.changed(chord); leadVel_ = 88; }
    return c;
}

inline void Nebula::pairInit()
{
    for (int p = 0; p < nebduo::kNumPairs; ++p)
        for (size_t i = 0; i < progNames_.size(); ++i)
        {
            if (progNames_[i] == nebduo::kPairs[p].solo) pairSolo_[p] = (int)i;
            if (progNames_[i] == nebduo::kPairs[p].bed) pairBed_[p] = (int)i;
        }
}

// A ready-made pair: both sounds, the key, who leads, the feel; DUO on. Audio thread.
inline void Nebula::pairGo(int p, uint64_t start)
{
    if (p < 0 || p >= nebduo::kNumPairs) return;
    const nebduo::Pair& a = nebduo::kPairs[p];
    quiet(kRoot, (float)a.root); quiet(kScale, (float)a.scale);
    quiet(kDuoChords, (float)a.lead); quiet(kDuoProg, (float)a.prog); quiet(kDuoBars, (float)a.bars);
    quiet(kPedal, a.pedal ? 1.0f : 0.0f); quiet(kBedGlide, a.glide); quiet(kDrama, a.drama);
    quiet(kMakeRoom, a.room); quiet(kBedVol, a.vol); quiet(kBedOct, (float)a.oct);
    quiet(kBedProg, (float)pairBed_[p]);
    quiet(kBedChord, (float)(a.lead == 2 ? nebduo::chordAt(a.prog, 0) : 1));
    quiet(kDuoPair, (float)(p + 1));
    quiet(kDuo, 1.0f);
    leadMode_ = -1;      // Auto starts from its first chord
    pairNow_ = true;
    duoKey_ = true;      // the SOLO's program leaves the key alone
    duoKeepKey();
    progGo(pairSolo_[p], start);
    sndCur_.store(pairSolo_[p], std::memory_order_relaxed);
    soundView(std::max(0, sndType_[(size_t)sndShown()]));
}

// Another sound in either place: it is no longer that pair.
inline void Nebula::pairCheck()
{
    const int p = clamp(getInt(kDuoPair), 0, nebduo::kNumPairs);
    if (p > 0 && (currentProgram() != pairSolo_[p - 1] || getInt(kBedProg) != pairBed_[p - 1])) { quiet(kDuoPair, 0.0f); dispReq_ = true; }
}

// ---- audio thread, the BED ----------------------------------------------------------------------------------------
inline bool Nebula::bedSounds() const
{
    for (const auto& v : voices_) if (v.env.isActive()) return true;
    return false;
}

inline void Nebula::bedEvent(const mpc::MidiEvent& ev)
{
    if (ev.data[0] != 0xF4) return;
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
                       | ((uint32_t)bedUp_ << 19) | ((uint32_t)std::min(guardLevel_, 3) << 21) | 0x80000000u;
    if (sig != bedSig_) { bedSig_ = sig; if (bedChord_ != 0) bedVoices(false); }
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
    if (vi >= 0 && !voices_[vi].env.isActive()) vi = role_[r] = -1;   // a program without sustain: it has died away
    if (note < 0)
    {
        if (vi >= 0) releaseVoice(voices_[vi], false);
        role_[r] = -1;
        return;
    }
    if (vi >= 0)
    {
        Voice& v = voices_[vi];
        if (v.note != note)
        {
            v.gl += 100.0f * (float)(v.note - note);
            v.glFrom = v.gl; v.glT = 0.0f;
            v.glLen = std::max(1.0f, bkGlide_ * (0.88f + 0.06f * (float)((r * 2) % 5)) * 0.001f * sr_ / (float)kChunk);
            v.note = note; v.baseHz = midiToHz((float)note);
        }
        if (hit)
        {
            if (fenvAmt_ != 0.0f) v.fenvStage = 0;           // the filter envelope speaks again with the chord
            if (ampSus_ < 0.5f) v.env.noteOn();              // a plucked program plays the new chord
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
        const float l = voices_[i].env.isActive() ? voices_[i].env.level() + 1.0f : 0.0f;
        if (l < lv) { lv = l; best = i; }
    }
    if (best < 0) return;
    role_[r] = best;
    Voice& v = voices_[best];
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
    auto now = [&](int r) { return role_[r] >= 0 ? voices_[role_[r]].note : -1; };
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
    const int up = std::max(0, bedUp_ - guardLevel_);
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
    static const char* const kN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    int rel[4];
    duoChordPcs(duoScale(getInt(kScale)), c, rel);
    const std::string r = kN[Harmony::pc(rel[0] + getInt(kRoot))];
    if (c == 8) return r + "5";
    const int t = Harmony::pc(rel[1] - rel[0]), f = Harmony::pc(rel[2] - rel[0]);
    return r + (t == 3 ? "m" : "") + (f == 10 ? "7" : "");
}
