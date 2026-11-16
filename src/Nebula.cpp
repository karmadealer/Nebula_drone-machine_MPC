// Nebula - ambient drone machine for the MPC, by KD.
//
// SPDX-License-Identifier: MIT
//
// PHASE 1: core drone engine, Hold system, filter/envelope, FX chain, 4 starter programs.
// Parameter ids and order are PERMANENT; new parameters are appended at the end of the enum.
//
// Signal flow
//   Voice (max 8, "Voices" limits how many sound):
//     Osc1 (morph Sine>Tri>Saw>Square, unison 1-7) + Osc2 (same) + Sub sine (-1 oct of Osc1)
//     pitch = note + octave/semi/fine + Drift (slow random walk per voice) + Wow (tape wobble)
//     -> stereo SVF low-pass (cutoff + slow filter LFO) -> amp ADSR x velocity
//   Noise layer: white noise -> band-pass (Noise Tone) x level x sum of voice envelopes
//   Bus: Low Cut (high-pass 20-200 Hz) -> Air (high shelf) -> Tape saturation -> Ensemble
//        -> Stereo delay (sync, feedback, tone) -> Shimmer reverb (size, pre-delay, damping,
//        Bloom, shimmer, Freeze) -> DC blocker -> Master -> limiter -> soft clip
//
// Hold system (separate from Reverb Freeze), max 4 held notes:
//   Normal : HOLD works like a sustain pedal.
//   Latch  : HOLD keeps the last chord; a new chord (after all keys up) replaces it (crossfade).
//   Drone  : notes are added to the drone; playing a held note again removes it.
//   Layer  : the first chord after HOLD becomes the drone; later notes play normally on top.
//   HOLD off releases the held notes with Hold Fade; RELEASE (every press) does too and keeps
//   HOLD armed. Transport stop / All Notes Off: Normal releases everything; Latch, Drone and
//   Layer keep the drone and release only notes that were not held. Program change keeps HOLD,
//   its mode and the drone; the sound glides to the new program. Project reload restores the
//   held notes (Latch/Drone/Layer) from the extra state.

#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/svf.h"
#include "dsp/adsr.h"
#include "dsp/smoother.h"
#include "dsp/onepole.h"
#include "dsp/biquad.h"
#include "dsp/lfo.h"
#include "dsp/noise.h"
#include "dsp/tempo.h"
#include "NebulaFx.h"

#include <atomic>
#include <cstring>
#include <utility>

using namespace mpc::dsp;
using namespace nebula;

class Nebula : public mpc::Plugin
{
public:
    // One entry per parameter, in addParam() order. Never reorder; append only.
    enum Params
    {
        kMaster,      // 0: master volume (host nudges param 0 on every load: harmless)
        kOsc1Wave,    // osc 1 base shape
        kAttack,      // amp attack, up to 20 s
        kRelease,     // amp release, up to 30 s
        kCutoff,      // low-pass cutoff
        kReso,        // low-pass resonance
        // ---- Phase 1 ----
        kOsc1Morph,   // crossfade from the base shape towards the next one
        kOsc1Level,
        kOsc1Oct,
        kOsc1Semi,
        kOsc1Fine,
        kOsc1Pan,
        kOsc2Wave,
        kOsc2Morph,
        kOsc2Level,
        kOsc2Oct,
        kOsc2Semi,
        kOsc2Fine,
        kOsc2Pan,
        kUnison,      // 1-7 oscillators per osc
        kDetune,      // unison spread in cents
        kSpread,      // unison stereo spread
        kSubLevel,    // sine one octave below osc 1
        kNoiseLevel,
        kNoiseTone,   // noise band-pass centre
        kAir,         // high shelf on the synth bus
        kDrift,       // slow random pitch per voice
        kWow,         // tape wow + flutter
        kHoldMode,    // Normal / Latch / Drone / Layer
        kHold,        // HOLD switch
        kReleaseBtn,  // RELEASE: every press releases the held drone
        kHoldFade,    // release time of held notes (crossfade)
        kLowCut,      // high-pass 20-200 Hz
        kLfoRate,     // slow filter LFO
        kLfoDepth,
        kDrive,       // tape saturation
        kEnsMix,      // ensemble / chorus
        kEnsDepth,
        kDlySync,
        kDlyDiv,
        kDlyTime,
        kDlyFb,
        kDlyTone,
        kDlyMix,
        kRevSize,
        kRevPre,
        kRevDamp,
        kBloom,
        kShimmer,
        kRevMix,
        kFreeze,      // Reverb Freeze: holds the reverb tail
        kVoices,      // CPU limit: voices that may sound at once
        kNumParams
    };

    enum HoldMode { kModeNormal = 0, kModeLatch, kModeDrone, kModeLayer };

    // Version of the extra-state block. v1: magic + version. v2: + held notes.
    static constexpr uint32_t kSchemaVersion = 2;

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Nebula";
        i.vendor = "KD";
        i.uniqueId = MPC_FOURCC('K', 'V', 'Z', 'T');   // must match "uid" in plugin.json
        i.version = 1100;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    Nebula() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        const std::vector<std::string> waves = {"Sine", "Triangle", "Saw", "Square"};
        addParam(floatParam ("vol",       "Master",      -40.0f, 6.0f, -6.0f, "dB", 1));
        addParam(choiceParam("osc1wave",  "Osc1 Wave",   waves, 2));
        addParam(logParam   ("atk",       "Amp Attack",  1.0f, 20000.0f, 2500.0f, "ms", 0));
        addParam(logParam   ("rel",       "Amp Release", 10.0f, 30000.0f, 6000.0f, "ms", 0));
        addParam(logParam   ("cutoff",    "Cutoff",      40.0f, 18000.0f, 2200.0f, "Hz", 0));
        addParam(floatParam ("reso",      "Resonance",   0.0f, 90.0f, 15.0f, "%", 0));

        addParam(floatParam ("osc1morph", "Osc1 Morph",  0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("osc1lvl",   "Osc1 Level",  0.0f, 100.0f, 75.0f, "%", 0));
        addParam(intParam   ("osc1oct",   "Osc1 Oct",    -2, 2, 0));
        addParam(intParam   ("osc1semi",  "Osc1 Semi",   -12, 12, 0, "st"));
        addParam(floatParam ("osc1fine",  "Osc1 Fine",   -50.0f, 50.0f, 0.0f, "ct", 0));
        addParam(floatParam ("osc1pan",   "Osc1 Pan",    -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("osc2wave",  "Osc2 Wave",   waves, 1));
        addParam(floatParam ("osc2morph", "Osc2 Morph",  0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("osc2lvl",   "Osc2 Level",  0.0f, 100.0f, 50.0f, "%", 0));
        addParam(intParam   ("osc2oct",   "Osc2 Oct",    -2, 2, 0));
        addParam(intParam   ("osc2semi",  "Osc2 Semi",   -12, 12, 7, "st"));
        addParam(floatParam ("osc2fine",  "Osc2 Fine",   -50.0f, 50.0f, 4.0f, "ct", 0));
        addParam(floatParam ("osc2pan",   "Osc2 Pan",    -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(intParam   ("unison",    "Unison",      1, kMaxUni, 3));
        addParam(floatParam ("detune",    "Detune",      0.0f, 50.0f, 12.0f, "ct", 1));
        addParam(floatParam ("spread",    "Spread",      0.0f, 100.0f, 70.0f, "%", 0));
        addParam(floatParam ("sublvl",    "Sub Level",   0.0f, 100.0f, 20.0f, "%", 0));
        addParam(floatParam ("noiselvl",  "Noise Level", 0.0f, 100.0f, 6.0f, "%", 0));
        addParam(logParam   ("noisetone", "Noise Tone",  200.0f, 8000.0f, 2500.0f, "Hz", 0));
        addParam(floatParam ("air",       "Air",         0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam ("drift",     "Drift",       0.0f, 100.0f, 30.0f, "%", 0));
        addParam(floatParam ("wow",       "Wow",         0.0f, 100.0f, 12.0f, "%", 0));
        addParam(choiceParam("holdmode",  "Hold Mode",   {"Normal", "Latch", "Drone", "Layer"}, kModeDrone));
        addParam(boolParam  ("hold",      "HOLD",        false));
        addParam(boolParam  ("relbtn",    "RELEASE",     false));
        addParam(logParam   ("holdfade",  "Hold Fade",   100.0f, 30000.0f, 8000.0f, "ms", 0));
        addParam(logParam   ("lowcut",    "Low Cut",     20.0f, 200.0f, 40.0f, "Hz", 0));
        addParam(logParam   ("lforate",   "LFO Rate",    0.01f, 2.0f, 0.07f, "Hz", 2));
        addParam(floatParam ("lfodepth",  "LFO Depth",   0.0f, 100.0f, 25.0f, "%", 0));
        addParam(floatParam ("drive",     "Tape Drive",  0.0f, 100.0f, 15.0f, "%", 0));
        addParam(floatParam ("ensmix",    "Ensemble",    0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam ("ensdepth",  "Ens Depth",   0.0f, 100.0f, 50.0f, "%", 0));
        addParam(boolParam  ("dlysync",   "Dly Sync",    true));
        addParam(choiceParam("dlydiv",    "Dly Div",     divisionNames(), 12));
        addParam(logParam   ("dlytime",   "Dly Time",    20.0f, 2000.0f, 450.0f, "ms", 0));
        addParam(floatParam ("dlyfb",     "Dly Feedbk",  0.0f, 95.0f, 40.0f, "%", 0));
        addParam(logParam   ("dlytone",   "Dly Tone",    500.0f, 12000.0f, 3500.0f, "Hz", 0));
        addParam(floatParam ("dlymix",    "Dly Mix",     0.0f, 100.0f, 18.0f, "%", 0));
        addParam(floatParam ("revsize",   "Rev Size",    0.0f, 100.0f, 70.0f, "%", 0));
        addParam(floatParam ("revpre",    "Pre-Delay",   0.0f, 250.0f, 40.0f, "ms", 0));
        addParam(floatParam ("revdamp",   "Damping",     0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("bloom",     "Bloom",       0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("shimmer",   "Shimmer",     0.0f, 100.0f, 15.0f, "%", 0));
        addParam(floatParam ("revmix",    "Rev Mix",     0.0f, 100.0f, 45.0f, "%", 0));
        addParam(boolParam  ("freeze",    "Freeze",      false));
        addParam(intParam   ("voices",    "Voices",      2, kMaxVoices, 8));

        if (numParams() != kNumParams) mpc::log("Nebula: parameter count mismatch");
        WavetableSine::lookup(0.0f);   // build the shared sine table here, not on the audio thread

        // Programs: defaults plus overrides. Program 0 and 1 keep their Phase 0 names.
        prog("Init Nebula", {});
        prog("Soft Glow", {{kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Morph, 0},
                           {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 8},
                           {kCutoff, 1500}, {kAttack, 4000}, {kRelease, 9000}, {kAir, 50},
                           {kDrift, 20}, {kWow, 5}, {kDlyMix, 12}, {kRevSize, 80}, {kRevMix, 55},
                           {kShimmer, 30}, {kBloom, 70}});
        prog("Faded Memory", {{kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Morph, 0}, {kOsc2Oct, -1},
                              {kOsc2Semi, 0}, {kOsc2Fine, -6}, {kOsc2Level, 45}, {kUnison, 4},
                              {kDetune, 18}, {kSubLevel, 35}, {kNoiseLevel, 14}, {kNoiseTone, 900},
                              {kAir, 0}, {kDrift, 55}, {kWow, 45}, {kCutoff, 900}, {kReso, 25},
                              {kLfoRate, 0.04f}, {kLfoDepth, 35}, {kDrive, 45}, {kEnsMix, 55},
                              {kDlyDiv, 13}, {kDlyFb, 55}, {kDlyTone, 1800}, {kDlyMix, 25},
                              {kRevSize, 60}, {kRevDamp, 75}, {kBloom, 40}, {kShimmer, 0},
                              {kRevMix, 40}, {kLowCut, 30}});
        prog("Shimmer Halo", {{kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 1}, {kOsc2Morph, 0},
                              {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 7},
                              {kDetune, 10}, {kSpread, 100}, {kSubLevel, 10}, {kNoiseLevel, 10},
                              {kNoiseTone, 6000}, {kAir, 70}, {kDrift, 25}, {kWow, 8},
                              {kCutoff, 5000}, {kReso, 10}, {kAttack, 6000}, {kRelease, 15000},
                              {kLowCut, 120}, {kDrive, 5}, {kEnsMix, 40}, {kDlyDiv, 9},
                              {kDlyFb, 55}, {kDlyTone, 6000}, {kDlyMix, 22}, {kRevSize, 95},
                              {kRevPre, 120}, {kRevDamp, 20}, {kBloom, 90}, {kShimmer, 55},
                              {kRevMix, 60}, {kVoices, 6}});
    }

    // ----- lifecycle ----------------------------------------------------------
    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sr_ = (float)sampleRate;
        for (auto& v : voices_)
        {
            v.fl.setSampleRate(sampleRate); v.fr.setSampleRate(sampleRate);
            v.env.setSampleRate(sampleRate);
        }
        noiseFL_.setSampleRate(sampleRate); noiseFR_.setSampleRate(sampleRate);
        filtLfo_.setSampleRate(sampleRate);
        filtLfo_.setShape(LFO::Shape::Sine);
        ens_.prepare(sampleRate);
        delay_.prepare(sampleRate);
        reverb_.prepare(sampleRate);
        limiter_.prepare(sampleRate);
        dcL_.prepare(sampleRate); dcR_.prepare(sampleRate);
        master_.setTime(30.0f, sampleRate);
        ctrlCoef_ = 1.0f - std::exp(-(float)kChunk / (0.03f * sr_));    // ~30 ms glide at chunk rate
        driftCoef_ = 1.0f - std::exp(-(float)kChunk / (1.5f * sr_));    // ~1.5 s drift glide
        hardResetPending_ = true;
        reset();
    }

    void reset() override
    {
        const uint32_t seq = stagedSeq_.load(std::memory_order_acquire);
        const bool newState = seq != adoptedSeq_;

        if (hardResetPending_)
        {
            hardResetPending_ = false;
            for (auto& v : voices_) { v.env.reset(); v.fl.reset(); v.fr.reset(); v.note = -1; v.gate = v.held = false; }
            std::memset(keyDown_, 0, sizeof(keyDown_)); keysDown_ = 0;
            readParams(nullptr);   // targets first, so the FX resets below start at them
            snapControls();
            noiseFL_.reset(); noiseFR_.reset(); filtLfo_.reset();
            hp_.reset(); air_.reset(); satL_.reset(); satR_.reset();
            ens_.reset(); delay_.reset(); reverb_.reset(); limiter_.reset();
            dcL_.reset(); dcR_.reset();
            master_.snap(dbToGain(get(kMaster)));
            delay_.snapTime(dlyTarget_);
            lastHold_ = getBool(kHold);
            lastMode_ = getInt(kHoldMode);
            layerCapturing_ = true;
            lastPlaying_ = false;
        }
        else if (!newState)
        {
            // Program change: keep HOLD, its mode and the drone; everything else glides.
            set(kHold, lastHold_ ? 1.0f : 0.0f);
            set(kHoldMode, (float)lastMode_);
        }
        lastRelBtn_ = getBool(kReleaseBtn);

        if (newState)
        {
            adoptedSeq_ = seq;
            const int mode = getInt(kHoldMode);
            if (getBool(kHold) && mode != kModeNormal && stagedCount_ > 0)
            {
                releaseHeld();
                for (int i = 0; i < stagedCount_; ++i) startVoice(stagedNotes_[i], stagedVels_[i], true);
                lastHold_ = true;
                lastMode_ = mode;
                layerCapturing_ = false;
            }
            publishHeld();
        }
    }

    // ----- state --------------------------------------------------------------
    // Layout: "NEBX", u32 schema version, then (v2) u8 count, count x {u8 note, u8 velocity}.
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        const char magic[4] = {'N', 'E', 'B', 'X'};
        out.insert(out.end(), magic, magic + 4);
        const uint32_t v = kSchemaVersion;
        for (int b = 0; b < 4; ++b) out.push_back((uint8_t)(v >> (8 * b)));
        const uint32_t notes = heldNotesSnap_.load(std::memory_order_acquire);
        const uint32_t vels = heldVelsSnap_.load(std::memory_order_acquire);
        uint8_t n[kMaxHeld], vl[kMaxHeld];
        int count = 0;
        for (int i = 0; i < kMaxHeld; ++i)
        {
            const uint8_t note = (uint8_t)(notes >> (8 * i));
            if (note == 0xFF) continue;
            n[count] = note; vl[count] = (uint8_t)(vels >> (8 * i)); ++count;
        }
        out.push_back((uint8_t)count);
        for (int i = 0; i < count; ++i) { out.push_back(n[i]); out.push_back(vl[i]); }
    }

    void loadExtraState(const uint8_t* data, size_t size) override
    {
        if (size < 8 || std::memcmp(data, "NEBX", 4) != 0) return;
        uint32_t v = 0;
        for (int b = 0; b < 4; ++b) v |= (uint32_t)data[4 + b] << (8 * b);
        int count = 0;
        if (v >= 2 && size >= 9)
        {
            count = data[8] > kMaxHeld ? kMaxHeld : data[8];
            if (size < 9 + (size_t)count * 2) count = (int)((size - 9) / 2);
            for (int i = 0; i < count; ++i)
            {
                stagedNotes_[i] = data[9 + 2 * i] & 0x7F;
                stagedVels_[i] = clamp((int)data[10 + 2 * i], 1, 127);
            }
        }
        stagedCount_ = count;
        stagedSeq_.fetch_add(1, std::memory_order_acq_rel);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        if (index == kHold)
        {
            const int n = heldCountSnap_.load(std::memory_order_relaxed);
            if (plain < 0.5f) out = "Off";
            else if (n > 0) { out = "Held "; out += (char)('0' + n); }
            else out = "Armed";
            return true;
        }
        if (index == kOsc1Oct || index == kOsc2Oct)
        {
            const int o = (int)std::lround(plain);
            out = o > 0 ? "+" : ""; out += std::to_string(o); out += " oct";
            return true;
        }
        return false;
    }

    // ----- audio --------------------------------------------------------------
    void process(mpc::ProcessContext& ctx) override
    {
        readParams(&ctx);
        handleHoldControls(ctx);

        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            if (ev.sampleOffset > pos) { render(ctx, pos, ev.sampleOffset); pos = ev.sampleOffset; }
            handleMidi(ev);
        }
        render(ctx, pos, ctx.numFrames);

        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;

        // Bus EQ: Low Cut, Air.
        hp_.setCoeffs(BiquadCoeffs::highpass(sr_, lowCut_, 0.7071f));
        air_.setCoeffs(BiquadCoeffs::highShelf(sr_, 5000.0f, 0.7071f, airDb_));
        if (R != L) { hp_.processBlock(L, R, n); air_.processBlock(L, R, n); }

        const float satMix = clamp(drive_ * 3.0f, 0.0f, 1.0f);
        const float pre = 1.0f + 5.0f * drive_, bias = 0.15f * drive_;
        const float comp = 1.0f / (1.0f + 4.0f * drive_), biasOut = fastTanh(bias);
        satL_.setCutoff(20000.0f - 12000.0f * drive_, sr_); satR_.setCutoff(20000.0f - 12000.0f * drive_, sr_);
        const float revDry = std::cos(revMix_ * kHalfPi), revWet = std::sin(revMix_ * kHalfPi);

        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            // Tape saturation (asymmetric tanh + gentle top roll-off).
            if (satMix > 0.0f)
            {
                const float sl = satL_.process((fastTanh(pre * l + bias) - biasOut) * comp);
                const float sr = satR_.process((fastTanh(pre * r + bias) - biasOut) * comp);
                l += satMix * (sl - l); r += satMix * (sr - r);
            }
            ens_.process(l, r, ensMix_, ensDepth_);
            delay_.process(l, r, dlyMix_);
            float wl, wr;
            reverb_.process(l, r, wl, wr);
            l = l * revDry + wl * revWet;
            r = r * revDry + wr * revWet;

            // Output safety: DC blocker, master gain, limiter, soft clip.
            const float g = master_.process();
            l = sanitize(dcL_.process(l)) * g;
            r = sanitize(dcR_.process(r)) * g;
            limiter_.process(l, r);
            L[i] = softClip(l);
            if (R != L) R[i] = softClip(r);
        }
    }

private:
    static constexpr int kMaxVoices = 8;
    static constexpr int kMaxUni = 7;
    static constexpr int kMaxHeld = 4;
    static constexpr int kChunk = 32;          // control-rate interval in samples
    static constexpr float kVoiceGain = 0.22f;

    struct Voice
    {
        MorphOsc o1[kMaxUni], o2[kMaxUni];
        float subPh = 0.0f, subInc = 0.0f;
        SVF fl, fr;
        ADSR env;
        int note = -1;
        float vel = 1.0f, baseHz = 440.0f;
        bool gate = false;       // key (or capture) still down
        bool held = false;       // owned by the Hold system
        bool fadeRel = false;    // released by the Hold system: use Hold Fade
        uint32_t order = 0;
        float drift[2] = {0, 0}, driftT[2] = {0, 0};
        int driftCnt[2] = {0, 0};
        Xorshift32 rng;
    };

    // ---- helpers -------------------------------------------------------------
    void prog(const char* name, std::initializer_list<std::pair<int, float>> ov)
    {
        std::vector<float> v((size_t)numParams());
        for (int i = 0; i < numParams(); ++i) v[(size_t)i] = param(i).def;
        for (const auto& p : ov) v[(size_t)p.first] = p.second;
        addProgram(name, v);
    }

    // Per-block parameter read (ctx may be null in reset()).
    void readParams(const mpc::ProcessContext* ctx)
    {
        voiceLimit_ = clamp(getInt(kVoices), 2, kMaxVoices);
        unison_ = clamp(getInt(kUnison), 1, kMaxUni);
        pos1T_ = (float)getInt(kOsc1Wave) + get(kOsc1Morph) * 0.01f;
        pos2T_ = (float)getInt(kOsc2Wave) + get(kOsc2Morph) * 0.01f;
        cents1T_ = getInt(kOsc1Oct) * 1200.0f + getInt(kOsc1Semi) * 100.0f + get(kOsc1Fine);
        cents2T_ = getInt(kOsc2Oct) * 1200.0f + getInt(kOsc2Semi) * 100.0f + get(kOsc2Fine);
        subT_ = get(kSubLevel) * 0.01f * 0.8f;
        noiseT_ = get(kNoiseLevel) * 0.01f * 0.5f;
        noiseTone_ = clamp(get(kNoiseTone), 200.0f, 8000.0f);
        cutLogT_ = std::log2(clamp(get(kCutoff), 40.0f, 18000.0f));
        reso_ = clamp(get(kReso) * 0.01f, 0.0f, 0.9f);
        lfoDepth_ = get(kLfoDepth) * 0.01f * 1.5f;   // octaves
        filtLfo_.setFrequency(clamp(get(kLfoRate), 0.01f, 2.0f));
        drift_ = get(kDrift) * 0.01f;
        wow_ = get(kWow) * 0.01f;
        ampAtk_ = get(kAttack); ampRel_ = get(kRelease); holdFade_ = get(kHoldFade);
        lowCut_ = clamp(get(kLowCut), 20.0f, 200.0f);
        airDb_ = get(kAir) * 0.01f * 8.0f;
        drive_ = get(kDrive) * 0.01f;
        ensMix_ = get(kEnsMix) * 0.01f; ensDepth_ = get(kEnsDepth) * 0.01f;
        dlyMix_ = get(kDlyMix) * 0.01f;
        revMix_ = clamp(get(kRevMix) * 0.01f, 0.0f, 1.0f);
        master_.setTarget(dbToGain(get(kMaster)));

        // Unison layout: detune ratios and pan/level gains per slot.
        const float det = get(kDetune), spr = get(kSpread) * 0.01f;
        const float p1 = get(kOsc1Pan) * 0.01f, p2 = get(kOsc2Pan) * 0.01f;
        const float l1 = get(kOsc1Level) * 0.01f, l2 = get(kOsc2Level) * 0.01f;
        const float norm = 1.0f / std::sqrt((float)unison_);
        for (int k = 0; k < kMaxUni; ++k)
        {
            const float d = unison_ == 1 ? 0.0f : -1.0f + 2.0f * (float)k / (float)(unison_ - 1);
            uniR1_[k] = std::exp2(d * det / 1200.0f);
            uniR2_[k] = std::exp2(-d * det * 0.83f / 1200.0f);
            const bool on = k < unison_;
            float gl, gr;
            equalPowerPan(clamp(p1 + d * spr, -1.0f, 1.0f), gl, gr);
            g1LT_[k] = on ? gl * l1 * norm : 0.0f; g1RT_[k] = on ? gr * l1 * norm : 0.0f;
            equalPowerPan(clamp(p2 - d * spr, -1.0f, 1.0f), gl, gr);
            g2LT_[k] = on ? gl * l2 * norm : 0.0f; g2RT_[k] = on ? gr * l2 * norm : 0.0f;
        }

        // Delay time: synced to the MPC tempo (120 BPM if none) or free.
        double bpm = 120.0;
        if (ctx && ctx->transport.tempoValid) bpm = ctx->transport.bpm;
        dlyTarget_ = getBool(kDlySync) ? beatsToSamples(divisionBeats(getInt(kDlyDiv)), bpm, sr_)
                                       : get(kDlyTime) * 0.001f * sr_;
        delay_.set(dlyTarget_, get(kDlyFb) * 0.01f, get(kDlyTone));

        freezeT_ = getBool(kFreeze) ? 1.0f : 0.0f;
        const int frames = ctx ? ctx->numFrames : 0;
        freeze_ += (freezeT_ - freeze_) * clamp((float)frames / (0.3f * sr_), 0.0f, 1.0f);   // ~300 ms crossfade
        if (!ctx) freeze_ = freezeT_;
        reverb_.set(get(kRevSize) * 0.01f, get(kRevPre), get(kRevDamp) * 0.01f,
                    get(kBloom) * 0.01f, get(kShimmer) * 0.01f, freeze_);

        for (auto& v : voices_) v.env.set(ampAtk_, 500.0f, 1.0f, v.fadeRel ? holdFade_ : ampRel_);
    }

    void snapControls()
    {
        for (int k = 0; k < kMaxUni; ++k) { g1L_[k] = g1LT_[k]; g1R_[k] = g1RT_[k]; g2L_[k] = g2LT_[k]; g2R_[k] = g2RT_[k]; }
        pos1_ = pos1T_; pos2_ = pos2T_; cents1_ = cents1T_; cents2_ = cents2T_;
        sub_ = subT_; noise_ = noiseT_; cutLog_ = cutLogT_;
    }

    // ---- Hold system -----------------------------------------------------------
    void handleHoldControls(const mpc::ProcessContext& ctx)
    {
        const bool hold = getBool(kHold);
        const int mode = getInt(kHoldMode);
        const bool relBtn = getBool(kReleaseBtn);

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
            enforceHeldMax();
        }
        else if (!hold && lastHold_)
        {
            for (auto& v : voices_)
                if (v.held) { if (v.gate) v.held = false; else releaseVoice(v, true); }
        }
        lastHold_ = hold;

        if (relBtn != lastRelBtn_)
        {
            lastRelBtn_ = relBtn;
            releaseHeld();
            if (mode == kModeLayer) layerCapturing_ = true;
        }

        const bool playing = ctx.transport.valid && ctx.transport.playing;
        if (lastPlaying_ && !playing) allNotesOff();
        lastPlaying_ = playing;
        publishHeld();
    }

    void handleMidi(const mpc::MidiEvent& ev)
    {
        if (ev.isNoteOn()) noteOn(ev.note() & 0x7F, ev.velocity());
        else if (ev.isNoteOff()) noteOff(ev.note() & 0x7F);
        else if (ev.isAllNotesOff()) allNotesOff();
        else if (ev.isPitchBend()) bendCents_ = (float)ev.pitchBend() / 8192.0f * 200.0f;
        else return;
        publishHeld();
    }

    void noteOn(int n, int vel)
    {
        if (!keyDown_[n]) { keyDown_[n] = true; ++keysDown_; }
        const bool hold = getBool(kHold);
        if (!hold) { startVoice(n, vel, false); return; }
        switch (getInt(kHoldMode))
        {
            case kModeNormal:
                startVoice(n, vel, true);
                break;
            case kModeLatch:
                if (keysDown_ == 1) releaseHeld();          // new chord replaces the held one
                startVoice(n, vel, true);
                break;
            case kModeDrone:
            {
                Voice* h = findVoice(n, true);
                if (h && h->held) releaseVoice(*h, true);    // play a held note again: remove it
                else startVoice(n, vel, true);
                break;
            }
            case kModeLayer:
            default:
                startVoice(n, vel, layerCapturing_);
                break;
        }
        enforceHeldMax();
    }

    void noteOff(int n)
    {
        if (keyDown_[n]) { keyDown_[n] = false; --keysDown_; }
        for (auto& v : voices_)
        {
            if (v.note != n || !v.gate || !v.env.isActive()) continue;
            if (v.held) v.gate = false;
            else releaseVoice(v, false);
        }
        if (layerCapturing_ && keysDown_ == 0 && heldCount() > 0) layerCapturing_ = false;
    }

    // Transport stop, All Notes Off / All Sound Off.
    void allNotesOff()
    {
        std::memset(keyDown_, 0, sizeof(keyDown_)); keysDown_ = 0;
        const bool keepDrone = getBool(kHold) && getInt(kHoldMode) != kModeNormal;
        for (auto& v : voices_)
        {
            if (!v.env.isActive()) continue;
            if (v.held && keepDrone) { v.gate = false; continue; }
            if (v.gate || v.held) releaseVoice(v, v.held);
        }
        if (layerCapturing_ && heldCount() > 0) layerCapturing_ = false;
    }

    Voice* findVoice(int n, bool includeHeld)
    {
        for (auto& v : voices_)
            if (v.env.isActive() && v.note == n && (includeHeld || !v.held)) return &v;
        return nullptr;
    }

    int allocVoice(int n, bool held)
    {
        // Same note already sounding (and not part of a drone we must keep): reuse it.
        const bool layerDrone = getBool(kHold) && getInt(kHoldMode) == kModeLayer && !held;
        if (Voice* v = findVoice(n, !layerDrone)) return (int)(v - voices_);
        int active = 0, freeIdx = -1;
        for (int i = 0; i < kMaxVoices; ++i)
        {
            if (voices_[i].env.isActive()) ++active;
            else if (freeIdx < 0) freeIdx = i;
        }
        if (freeIdx >= 0 && active < voiceLimit_) return freeIdx;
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

    void startVoice(int n, int vel, bool held)
    {
        Voice& v = voices_[allocVoice(n, held)];
        const bool wasSounding = v.env.isActive();
        v.note = n;
        v.baseHz = midiToHz((float)n);
        v.vel = 0.55f + 0.45f * (float)clamp(vel, 1, 127) / 127.0f;
        v.gate = true;
        v.held = held;
        v.fadeRel = false;
        v.order = ++orderCounter_;
        if (!wasSounding)
        {
            v.rng.reseed(0x9E3779B9u ^ (uint32_t)(n * 7919 + orderCounter_ * 104729));
            for (int k = 0; k < kMaxUni; ++k) { v.o1[k].setPhase(v.rng.nextFloat()); v.o2[k].setPhase(v.rng.nextFloat()); }
            v.subPh = 0.0f;
            v.fl.reset(); v.fr.reset();
            for (int j = 0; j < 2; ++j) { v.drift[j] = v.driftT[j] = 0.0f; v.driftCnt[j] = 0; }
        }
        v.env.set(ampAtk_, 500.0f, 1.0f, ampRel_);
        v.env.noteOn();
        updateVoiceControl(v);
    }

    void releaseVoice(Voice& v, bool fade)
    {
        v.gate = false; v.held = false; v.fadeRel = fade;
        v.env.set(ampAtk_, 500.0f, 1.0f, fade ? holdFade_ : ampRel_);
        v.env.noteOff();
    }

    void releaseHeld()
    {
        for (auto& v : voices_) if (v.held && v.env.isActive()) releaseVoice(v, true);
    }

    int heldCount() const
    {
        int c = 0;
        for (const auto& v : voices_) if (v.held && v.env.isActive()) ++c;
        return c;
    }

    void enforceHeldMax()
    {
        while (heldCount() > kMaxHeld)
        {
            Voice* oldest = nullptr;
            for (auto& v : voices_)
                if (v.held && v.env.isActive() && (!oldest || v.order < oldest->order)) oldest = &v;
            if (!oldest) break;
            releaseVoice(*oldest, true);
        }
    }

    // Snapshot of the held notes for saveExtraState() and the HOLD value text.
    void publishHeld()
    {
        uint32_t notes = 0xFFFFFFFFu, vels = 0;
        int c = 0;
        for (const auto& v : voices_)
        {
            if (!(v.held && v.env.isActive()) || c >= kMaxHeld) continue;
            const int vel = clamp((int)std::lround((v.vel - 0.55f) / 0.45f * 127.0f), 1, 127);
            notes &= ~(0xFFu << (8 * c)); notes |= (uint32_t)v.note << (8 * c);
            vels |= (uint32_t)vel << (8 * c);
            ++c;
        }
        heldNotesSnap_.store(notes, std::memory_order_release);
        heldVelsSnap_.store(vels, std::memory_order_release);
        heldCountSnap_.store(c, std::memory_order_relaxed);
    }

    // ---- synthesis ---------------------------------------------------------------
    // Per-voice control: pitch (drift, wow, bend), oscillator increments, filter.
    void updateVoiceControl(Voice& v)
    {
        for (int j = 0; j < 2; ++j)
        {
            if (--v.driftCnt[j] <= 0)
            {
                v.driftT[j] = v.rng.nextBipolar();
                v.driftCnt[j] = (int)((1.0f + 3.0f * v.rng.nextFloat()) * sr_ / kChunk);   // new target every 1-4 s
            }
            v.drift[j] += driftCoef_ * (v.driftT[j] - v.drift[j]);
        }
        const float common = wowCents_ + bendCents_;
        const float f1 = v.baseHz * std::exp2((cents1_ + common + v.drift[0] * drift_ * 18.0f) / 1200.0f);
        const float f2 = v.baseHz * std::exp2((cents2_ + common + v.drift[1] * drift_ * 18.0f) / 1200.0f);
        const float inv = 1.0f / sr_;
        for (int k = 0; k < nUni_; ++k)
        {
            v.o1[k].setInc(f1 * uniR1_[k] * inv);
            v.o2[k].setInc(f2 * uniR2_[k] * inv);
        }
        v.subInc = clamp(f1 * 0.5f * inv, 0.0f, 0.45f);
        v.fl.set(cutHz_, reso_);
        v.fr.set(cutHz_, reso_);
    }

    // Global control at chunk rate: smoothing, filter LFO, wow, noise filter.
    void updateGlobalControl(int n)
    {
        const float c = ctrlCoef_;
        int nu = 0;
        for (int k = 0; k < kMaxUni; ++k)
        {
            g1L_[k] += c * (g1LT_[k] - g1L_[k]); g1R_[k] += c * (g1RT_[k] - g1R_[k]);
            g2L_[k] += c * (g2LT_[k] - g2L_[k]); g2R_[k] += c * (g2RT_[k] - g2R_[k]);
            if (g1L_[k] + g1R_[k] + g2L_[k] + g2R_[k] > 1.0e-4f) nu = k + 1;
        }
        nUni_ = nu > unison_ ? nu : unison_;
        pos1_ += c * (pos1T_ - pos1_); pos2_ += c * (pos2T_ - pos2_);
        cents1_ += c * (cents1T_ - cents1_); cents2_ += c * (cents2T_ - cents2_);
        sub_ += c * (subT_ - sub_); noise_ += c * (noiseT_ - noise_);
        cutLog_ += c * (cutLogT_ - cutLog_);

        float lfo = 0.0f;
        for (int i = 0; i < n; ++i) lfo = filtLfo_.process();   // advance by the chunk length
        cutHz_ = clamp(std::exp2(cutLog_ + lfo * lfoDepth_), 30.0f, 19000.0f);

        // Wow (slow) + flutter (fast), in cents.
        wowPh_ += 0.55f * (float)n / sr_; if (wowPh_ >= 1.0f) wowPh_ -= 1.0f;
        flPh_ += 6.3f * (float)n / sr_; if (flPh_ >= 1.0f) flPh_ -= 1.0f;
        wowCents_ = wow_ * (14.0f * fastSin01(wowPh_) + 2.5f * fastSin01(flPh_));

        noiseFL_.set(noiseTone_, 0.35f); noiseFR_.set(noiseTone_ * 1.07f, 0.35f);
    }

    void render(mpc::ProcessContext& ctx, int from, int to)
    {
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        while (from < to)
        {
            const int n = (to - from) < kChunk ? (to - from) : kChunk;
            updateGlobalControl(n);
            const int w1 = ((int)pos1_) & 3, w2 = ((int)pos2_) & 3;
            const float f1 = pos1_ - std::floor(pos1_), f2 = pos2_ - std::floor(pos2_);
            float envSum = 0.0f;

            for (int vi = 0; vi < kMaxVoices; ++vi)
            {
                Voice& v = voices_[vi];
                if (!v.env.isActive()) continue;
                updateVoiceControl(v);
                for (int i = 0; i < n; ++i)
                {
                    float l = 0.0f, r = 0.0f;
                    for (int k = 0; k < nUni_; ++k)
                    {
                        const float a = v.o1[k].process(w1, f1);
                        const float b = v.o2[k].process(w2, f2);
                        l += a * g1L_[k] + b * g2L_[k];
                        r += a * g1R_[k] + b * g2R_[k];
                    }
                    const float s = sin01(v.subPh) * sub_;
                    v.subPh += v.subInc; if (v.subPh >= 1.0f) v.subPh -= 1.0f;
                    l += s; r += s;
                    const float g = v.env.process() * v.vel * kVoiceGain;
                    outL[from + i] += v.fl.process(l, 0) * g;
                    if (outR != outL) outR[from + i] += v.fr.process(r, 0) * g;
                }
                envSum += v.env.level() * v.vel;
                if (!v.env.isActive()) { v.held = false; v.gate = false; v.note = -1; }
            }

            // Noise layer follows the voices that are sounding.
            const float nAmt = noise_ * clamp(envSum, 0.0f, 1.5f) * kVoiceGain;
            if (nAmt > 1.0e-6f)
                for (int i = 0; i < n; ++i)
                {
                    outL[from + i] += noiseFL_.process(noiseL_.process(), 1) * nAmt;
                    if (outR != outL) outR[from + i] += noiseFR_.process(noiseR_.process(), 1) * nAmt;
                }
            from += n;
        }
    }

    // ---- state -----------------------------------------------------------------
    float sr_ = 44100.0f;
    Voice voices_[kMaxVoices];
    uint32_t orderCounter_ = 0;
    bool keyDown_[128] = {};
    int keysDown_ = 0;
    bool lastHold_ = false, lastRelBtn_ = false, lastPlaying_ = false, layerCapturing_ = true;
    int lastMode_ = kModeDrone;
    bool hardResetPending_ = true;

    // Per-block values.
    int voiceLimit_ = 8, unison_ = 3, nUni_ = 3;
    float pos1T_ = 2, pos2T_ = 1, cents1T_ = 0, cents2T_ = 0, subT_ = 0, noiseT_ = 0, cutLogT_ = 11;
    float pos1_ = 2, pos2_ = 1, cents1_ = 0, cents2_ = 0, sub_ = 0, noise_ = 0, cutLog_ = 11, cutHz_ = 2000;
    float uniR1_[kMaxUni] = {}, uniR2_[kMaxUni] = {};
    float g1LT_[kMaxUni] = {}, g1RT_[kMaxUni] = {}, g2LT_[kMaxUni] = {}, g2RT_[kMaxUni] = {};
    float g1L_[kMaxUni] = {}, g1R_[kMaxUni] = {}, g2L_[kMaxUni] = {}, g2R_[kMaxUni] = {};
    float reso_ = 0.15f, lfoDepth_ = 0.0f, drift_ = 0.0f, wow_ = 0.0f, noiseTone_ = 2500.0f;
    float ampAtk_ = 2500.0f, ampRel_ = 6000.0f, holdFade_ = 8000.0f;
    float lowCut_ = 40.0f, airDb_ = 0.0f, drive_ = 0.0f, ensMix_ = 0.0f, ensDepth_ = 0.5f;
    float dlyMix_ = 0.0f, dlyTarget_ = 20000.0f, revMix_ = 0.4f, freeze_ = 0.0f, freezeT_ = 0.0f;
    float ctrlCoef_ = 0.05f, driftCoef_ = 0.001f;
    float wowPh_ = 0.0f, flPh_ = 0.0f, wowCents_ = 0.0f, bendCents_ = 0.0f;

    // DSP.
    LFO filtLfo_;
    WhiteNoise noiseL_{0x1234567u}, noiseR_{0x7654321u};
    SVF noiseFL_, noiseFR_;
    StereoBiquad hp_, air_;
    OnePoleLP satL_, satR_;
    Ensemble ens_;
    StereoDelay delay_;
    ShimmerReverb reverb_;
    Limiter limiter_;
    Smoother master_;
    DCBlocker dcL_, dcR_;

    // Held-note snapshot (audio thread -> UI thread) and staged state (UI -> audio thread).
    std::atomic<uint32_t> heldNotesSnap_{0xFFFFFFFFu}, heldVelsSnap_{0};
    std::atomic<int> heldCountSnap_{0};
    std::atomic<uint32_t> stagedSeq_{0};
    uint32_t adoptedSeq_ = 0;
    int stagedNotes_[kMaxHeld] = {}, stagedVels_[kMaxHeld] = {}, stagedCount_ = 0;
};

MPC_PLUGIN_ENTRY(Nebula)
