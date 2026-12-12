// VoiceEngine: the voices of the synth and who plays them.
//
//   keys       which keys are down (keyDown / keysDown) and the order notes came in
//   HOLD       Normal / Latch / Drone / Layer: which notes the Hold system owns (held), the
//              HOLD / RELEASE / Hold Mode edges of the block start (holdControls), at most
//              kMaxHeld held notes (the oldest goes), the held notes published for the state
//              and the value texts (publishHeld)
//   allocation the same note again, else a free voice under the Voices limit, else a steal:
//              the oldest releasing, then the oldest playing, then the oldest held
//   Express    channel / poly aftertouch (the loudest pad wins), the mod wheel, pitch bend:
//              targets only, the movement smooths them
//
// The voices themselves (Voice: oscillators, chord tones, filters, envelope, texture heads) are
// data; the synthesis that fills them is the VoiceSynth (NebulaVoiceSynth.h), with the VoiceFilter, VoiceStrum
// and ChordProgression, all owned here (Nebula orchestrates them in NebulaVoices.h). The engine reaches the
// rest of Nebula through a port P, called at the moment the old code read or did it:
//
//   Hold hold()                   HOLD and Hold Mode as they are now (a pad or the CC map may have
//                                 written them earlier in the block)
//   int forced()                  a voice DUO's BED chose for this note (-1: allocate)
//   int limit()                   the Voices limit for a new note
//   void sound(Voice&, bool was)  the synthesis start of a note (was: the voice was sounding)
//   void release(Voice&, bool f)  the synthesis release (f: Hold Fade instead of the release)
//
// MIDI decoding stays in Nebula: the engine gets notes and values.
#pragma once

#include "NebulaTypes.h"
#include "NebulaFx.h"        // MorphOsc
#include "NebulaEnv.h"       // AmpEnv
#include "NebulaTexture.h"   // TexVoice
#include "NebulaVoiceLP.h"
#include "NebulaVoiceFilter.h"
#include "NebulaVoiceStrum.h"
#include "NebulaVoiceProg.h"
#include "NebulaVoiceSynth.h"
#include "dsp/math.h"
#include "dsp/noise.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

class VoiceEngine
{
public:
    static constexpr int kMaxVoices = 8;
    static constexpr int kMaxUni = 7;
    static constexpr int kMaxHeld = 4;
    static constexpr int kSlots = 6;   // chord-tone slots per voice (4 sounding + 2 fading)
    static constexpr int kChunk = NebulaGrid::kChunk;
    enum HoldMode { kModeNormal = 0, kModeLatch, kModeDrone, kModeLayer };

    struct Hold { bool on; int mode; };   // HOLD, Hold Mode

    // One chord tone of a voice: a stereo pair of oscillators that crossfades in and out.
    struct Slot
    {
        nebula::MorphOsc oL, oR;
        int off = 0;                     // semitones from the played note
        float c = 0.0f, cT = 0.0f;       // pitch offset in cents (glides on tuning changes)
        float g = 0.0f, gT = 0.0f;       // gain and its target (0 = fading out / free)
        float a0 = 0.0f, a1 = 0.0f;      // output gain at the start / end of the current chunk
        float expC = 0.0f, expV = 1.0f;  // last exp2(c / 1200) and its input (exp2(0) = 1)
        float dia = 0.0f, diaT = 0.0f;   // Diatonic progression: cents on top of c (glides in Prog Glide)
    };

    struct Voice
    {
        nebula::MorphOsc o1[kMaxUni], o2[kMaxUni];
        Slot slots[kSlots];
        float tune = 0.0f, tuneT = 0.0f; // tuning offset of the played note in cents
        float dia = 0.0f, diaT = 0.0f;   // Diatonic progression: this note's cents beyond the progression's
        float subPh = 0.0f, subInc = 0.0f;
        VoiceLP fl, fr;                  // SVF low-pass with shared coefficients
        AmpEnv env;
        float envAtk = -1.0f, envRel = -1.0f;   // last env.set() arguments (-1 = none)
        float envDec = -1.0f, envSus = -1.0f, envAc = 0.0f, envRc = 0.0f;
        int note = -1;
        float vel = 1.0f, baseHz = 440.0f;
        bool gate = false;       // key (or capture) still down
        bool held = false;       // owned by the Hold system
        bool fadeRel = false;    // released by the Hold system: use Hold Fade
        uint32_t order = 0;
        float strumEnv[kSlots] = {}, strumLvl[kSlots] = {};   // Strum: per chord-tone envelope
        int strumLast = -1;              // the chord tone the last strum step played (Ratchet repeats it)
        float swellMs = 0.0f;            // Swell In: this note's attack is stretched to the swell's end (0 = none)
        VoiceLP f2l, f2r;                // filter 2 (own state, coefficients per control tick)
        VoiceLP fw, fwr;                 // LP24 Warm: the fixed-Q (0.707) stage after filter 1 (own state)
        // Filter envelope (control rate): fenv = the envelope (0..1), fenvBite = the Bite overshoot still on top,
        // fenvStage 0 attack, 1 fall / sustain, 2 release; age = control ticks since the note-on (VLFO Delay);
        // cutOfs = this voice's cutoff offset in octaves (envelope x Flt Env Amt + velocity + key).
        float fenv = 0.0f, fenvBite = 0.0f, fenvRelCoef = 0.0f, cutOfs = 0.0f;
        float cutSet = -1.0f, resSet = -1.0f;   // the cutoff / resonance its coefficients were made for (-1 = shared)
        int fenvStage = 2;
        uint32_t age = 0;
        nebula::MorphOsc sh1, sh2;       // subharmonics of Osc 1 / Osc 2 (mono, centre)
        // Cross FM: this voice's oscillator sum (mono, low-passed) of the current chunk and of
        // the previous one (what the other voices read), modulator low-pass states.
        float xfmCur[kChunk] = {}, xfmPrev[kChunk] = {};
        float xfmLp = 0.0f, xfmLpU[kMaxUni] = {};
        float xfmEg = 0.0f;              // envelope x velocity at the chunk start (latched in xfmTick)
        float combLp[2] = {0, 0};        // comb: loop damping state (the lines are the VoiceFilter's)
        int combW = 0;                   // comb write position
        float drift[2] = {0, 0}, driftT[2] = {0, 0};
        int driftCnt[2] = {0, 0};
        mpc::dsp::Xorshift32 rng;
        nebula::TexVoice tx;             // Texture heads (own random generator)
        // DUO's BED (NebulaDuo.h; all 0 in the SOLO): the glide to the note (cents, counted in control ticks), the
        // oscillators' snap to the chord (cents), the note the vibrato phase belongs to, the voice's part in the chord.
        float gl = 0.0f, glFrom = 0.0f, glT = 0.0f, glLen = 0.0f, oc1 = 0.0f, oc2 = 0.0f;
        int vibNote = 0, role = -1;
    };

    // ---- the voices -------------------------------------------------------------------------
    Voice* begin() { return voices_; }
    Voice* end() { return voices_ + kMaxVoices; }
    const Voice* begin() const { return voices_; }
    const Voice* end() const { return voices_ + kMaxVoices; }
    Voice& operator[](int i) { return voices_[i]; }
    const Voice& operator[](int i) const { return voices_[i]; }
    int index(const Voice& v) const { return (int)(&v - voices_); }
    uint32_t order() const { return order_; }   // the note-on counter (the last note's Voice::order)
    // The voices' filter (NebulaVoiceFilter.h): configuration, crossfade, comb lines, the shared low-pass.
    VoiceFilter& filter() { return filter_; }
    const VoiceFilter& filter() const { return filter_; }
    // Strum / Arp (NebulaVoiceStrum.h) and the chord progression (NebulaVoiceProg.h).
    VoiceStrum& strum() { return strum_; }
    const VoiceStrum& strum() const { return strum_; }
    ChordProgression& prog() { return prog_; }
    const ChordProgression& prog() const { return prog_; }
    VoiceSynth& synth() { return synth_; }
    const VoiceSynth& synth() const { return synth_; }

    // ---- keys -------------------------------------------------------------------------------
    bool keyDown(int n) const { return keyDown_[n]; }
    int keysDown() const { return keysDown_; }
    void clearKeys() { std::memset(keyDown_, 0, sizeof(keyDown_)); keysDown_ = 0; }

    // ---- HOLD -------------------------------------------------------------------------------
    // The block start: Hold Mode, HOLD and RELEASE edges, the transport stopping (every note off).
    template <class P>
    void holdControls(P& p, const ParamSnapshot::Hold& hs, bool playing)
    {
        const bool hold = hs.hold;
        const int mode = hs.mode;
        const bool relBtn = hs.releaseBtn;

        if (mode != lastMode_)
        {
            lastMode_ = mode;
            if (mode == kModeLayer) layerCapturing_ = heldCount() == 0;
        }
        if (hold && !lastHold_)
        {
            int marked = 0;
            for (auto& v : voices_)
                if (v.env.isActive() && v.gate && !v.held) { v.held = true; ++marked; }
            layerCapturing_ = (mode == kModeLayer) && marked == 0;
            enforceHeldMax(p);
        }
        else if (!hold && lastHold_)
        {
            for (auto& v : voices_)
                if (v.held) { if (v.gate) v.held = false; else p.release(v, true); }
        }
        lastHold_ = hold;

        if (relBtn != lastRelBtn_)
        {
            lastRelBtn_ = relBtn;
            releaseHeld(p);
            if (mode == kModeLayer) layerCapturing_ = true;
        }

        if (lastPlaying_ && !playing) allNotesOff(p);
        lastPlaying_ = playing;
        publishHeld();
    }

    // The HOLD edges as the engine last saw them, for those who run their own (DUO's BED) and
    // for a program change (which keeps HOLD and its mode).
    bool holdLatched() const { return lastHold_; }
    int holdModeSeen() const { return lastMode_; }
    void latch(bool hold) { lastHold_ = hold; }
    void seeMode(int mode) { lastMode_ = mode; }
    void seeRelease(bool rel) { lastRelBtn_ = rel; }   // a program change or a state load is not a press
    bool holdEdge(bool hold) { if (hold == lastHold_) return false; lastHold_ = hold; return true; }
    bool releaseEdge(bool rel) { if (rel == lastRelBtn_) return false; lastRelBtn_ = rel; return true; }
    // An opened instance: the edges at the parameters, Layer captures, the transport stopped.
    void resetHold(bool hold, int mode) { lastHold_ = hold; lastMode_ = mode; layerCapturing_ = true; lastPlaying_ = false; }
    // A loaded project's held notes were just started again: HOLD is on in its mode.
    void adoptHeld(int mode) { lastHold_ = true; lastMode_ = mode; layerCapturing_ = false; }
    // DUO's BED takes the notes that are down as its chord: no key stays down, the pressure eases
    // off like a hand, HOLD is on.
    void handOver()
    {
        clearKeys();
        std::memset(polyPress_, 0, sizeof polyPress_); polyMax_ = chanPress_ = 0.0f;
        layerCapturing_ = false;
        lastHold_ = true;
    }

    // ---- notes ------------------------------------------------------------------------------
    template <class P>
    void noteOn(P& p, int n, int vel)
    {
        if (!keyDown_[n]) { keyDown_[n] = true; ++keysDown_; }
        const Hold h = p.hold();
        if (!h.on) { start(p, n, vel, false); return; }
        switch (h.mode)
        {
            case kModeNormal:
                start(p, n, vel, true);
                break;
            case kModeLatch:
                if (keysDown_ == 1) releaseHeld(p);          // new chord replaces the held one
                start(p, n, vel, true);
                break;
            case kModeDrone:
            {
                Voice* v = find(n, true);
                if (v && v->held) p.release(*v, true);       // play a held note again: remove it
                else start(p, n, vel, true);
                break;
            }
            case kModeLayer:
            default:
                start(p, n, vel, layerCapturing_);
                break;
        }
        enforceHeldMax(p);
    }

    template <class P>
    void noteOff(P& p, int n)
    {
        if (keyDown_[n]) { keyDown_[n] = false; --keysDown_; }
        for (auto& v : voices_)
        {
            if (v.note != n || !v.gate || !v.env.isActive()) continue;
            if (v.held) v.gate = false;
            else p.release(v, false);
        }
        if (layerCapturing_ && keysDown_ == 0 && heldCount() > 0) layerCapturing_ = false;
    }

    // Transport stop, All Notes Off / All Sound Off: no key down, no pressure; a drone HOLD keeps
    // (every mode but Normal) stays.
    template <class P>
    void allNotesOff(P& p)
    {
        clearKeys();
        std::memset(polyPress_, 0, sizeof(polyPress_)); polyMax_ = 0.0f; chanPress_ = 0.0f;
        const Hold h = p.hold();
        const bool keepDrone = h.on && h.mode != kModeNormal;
        for (auto& v : voices_)
        {
            if (!v.env.isActive()) continue;
            if (v.held && keepDrone) { v.gate = false; continue; }
            if (v.gate || v.held) p.release(v, v.held);
        }
        if (layerCapturing_ && heldCount() > 0) layerCapturing_ = false;
    }

    // A note on a voice: allocated (or the one forced() names), its note, velocity and gate set,
    // then the synthesis start.
    template <class P>
    void start(P& p, int n, int vel, bool held)
    {
        const int forced = p.forced();
        Voice& v = voices_[forced >= 0 ? forced : alloc(p, n, held)];
        const bool wasSounding = v.env.isActive();
        if (forced < 0 && v.role >= 0) { v.role = -1; v.gl = v.glFrom = v.glLen = v.glT = v.oc1 = v.oc2 = 0.0f; }   // a chord voice of the BED before
        v.note = n;
        v.baseHz = mpc::dsp::midiToHz((float)n);
        v.vel = 0.55f + 0.45f * (float)mpc::dsp::clamp(vel, 1, 127) / 127.0f;
        v.gate = true;
        v.held = held;
        v.fadeRel = false;
        v.order = ++order_;
        p.sound(v, wasSounding);
    }

    Voice* find(int n, bool includeHeld)
    {
        for (auto& v : voices_)
            if (v.env.isActive() && v.note == n && (includeHeld || !v.held)) return &v;
        return nullptr;
    }

    template <class P>
    void releaseHeld(P& p)
    {
        for (auto& v : voices_) if (v.held && v.env.isActive()) p.release(v, true);
    }

    int heldCount() const
    {
        int c = 0;
        for (const auto& v : voices_) if (v.held && v.env.isActive()) ++c;
        return c;
    }

    template <class P>
    void enforceHeldMax(P& p)
    {
        while (heldCount() > kMaxHeld)
        {
            Voice* oldest = nullptr;
            for (auto& v : voices_)
                if (v.held && v.env.isActive() && (!oldest || v.order < oldest->order)) oldest = &v;
            if (!oldest) break;
            p.release(*oldest, true);
        }
    }

    // Snapshot of the held notes (audio thread -> the state save and the HOLD value text).
    void publishHeld()
    {
        uint32_t notes = 0xFFFFFFFFu, vels = 0;
        int c = 0;
        for (const auto& v : voices_)
        {
            if (!(v.held && v.env.isActive()) || c >= kMaxHeld) continue;
            const int vel = mpc::dsp::clamp((int)std::lround((v.vel - 0.55f) / 0.45f * 127.0f), 1, 127);
            notes &= ~(0xFFu << (8 * c)); notes |= (uint32_t)v.note << (8 * c);
            vels |= (uint32_t)vel << (8 * c);
            ++c;
        }
        heldNotesSnap_.store(notes, std::memory_order_release);
        heldVelsSnap_.store(vels, std::memory_order_release);
        heldCountSnap_.store(c, std::memory_order_relaxed);
    }
    uint32_t heldNotes() const { return heldNotesSnap_.load(std::memory_order_acquire); }   // 8 bits each, 0xFF = none
    uint32_t heldVels() const { return heldVelsSnap_.load(std::memory_order_acquire); }
    int heldShown() const { return heldCountSnap_.load(std::memory_order_relaxed); }

    // ---- Express ----------------------------------------------------------------------------
    // Values only set targets (the movement smooths them).
    void chanPressure(int value) { chanPress_ = (float)(value & 0x7F) * (1.0f / 127.0f); }
    void polyPressure(int note, int value)
    {
        polyPress_[note & 0x7F] = (float)(value & 0x7F) * (1.0f / 127.0f);
        updatePolyMax();
    }
    void padUp(int n) { if (polyPress_[n] != 0.0f) { polyPress_[n] = 0.0f; updatePolyMax(); } }   // no stuck pressure
    void modWheel(int value) { wheelT_ = (float)(value & 0x7F) * (1.0f / 127.0f); }
    void pitchBend(int value) { bendCents_ = (float)value / 8192.0f * 200.0f; }
    // The pressure target through Press Curve (0 Soft: responds early, 1 Linear, 2 Hard: needs a firm press).
    float pressure(int curve) const
    {
        const float x = mpc::dsp::clamp(std::max(chanPress_, polyMax_), 0.0f, 1.0f);
        if (curve == 0) return x * (2.0f - x);
        if (curve == 2) return x * x;
        return x;
    }
    float wheel() const { return wheelT_; }
    float bend() const { return bendCents_; }   // cents

private:
    VoiceFilter filter_;
    VoiceStrum strum_;
    ChordProgression prog_;
    VoiceSynth synth_;
    static_assert(VoiceSynth::kMaxVoices == kMaxVoices, "the synthesis renders every voice");
    static_assert(VoiceSynth::kSlots == kSlots, "the synthesis renders every chord-tone slot");
    static_assert(VoiceFilter::kMaxVoices == kMaxVoices, "the filter's side-by-side lanes cover every voice");
    static_assert(VoiceStrum::kSlots == kSlots, "Strum steps every chord-tone slot");

    template <class P>
    int alloc(P& p, int n, bool held)
    {
        // Same note already sounding (and not part of a drone we must keep): reuse it.
        const Hold h = p.hold();
        const bool layerDrone = h.on && h.mode == kModeLayer && !held;
        if (Voice* v = find(n, !layerDrone)) return index(*v);
        const int limit = p.limit();
        int active = 0, freeIdx = -1;
        for (int i = 0; i < kMaxVoices; ++i)
        {
            if (voices_[i].env.isActive()) ++active;
            else if (freeIdx < 0) freeIdx = i;
        }
        if (freeIdx >= 0 && active < limit) return freeIdx;
        // Steal: oldest releasing, then oldest playing, then oldest held.
        int best = -1;
        for (int pass = 0; pass < 3 && best < 0; ++pass)
            for (int i = 0; i < kMaxVoices; ++i)
            {
                const Voice& v = voices_[i];
                if (!v.env.isActive()) continue;
                const bool ok = pass == 0 ? (!v.gate && !v.held) : (pass == 1 ? !v.held : true);
                if (ok && (best < 0 || v.order < voices_[best].order)) best = i;
            }
        return best >= 0 ? best : 0;
    }

    void updatePolyMax()
    {
        float m = 0.0f;
        for (float pp : polyPress_) m = std::max(m, pp);
        polyMax_ = m;
    }

    Voice voices_[kMaxVoices];
    uint32_t order_ = 0;
    bool keyDown_[128] = {};
    int keysDown_ = 0;
    bool lastHold_ = false, lastRelBtn_ = false, lastPlaying_ = false, layerCapturing_ = true;
    int lastMode_ = kModeDrone;
    float polyPress_[128] = {};
    float chanPress_ = 0.0f, polyMax_ = 0.0f, wheelT_ = 0.0f;   // pressure, the mod wheel (targets)
    float bendCents_ = 0.0f;
    std::atomic<uint32_t> heldNotesSnap_{0xFFFFFFFFu}, heldVelsSnap_{0};
    std::atomic<int> heldCountSnap_{0};
};
