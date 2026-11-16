// Nebula - ambient drone machine for the MPC, by KD.
//
// SPDX-License-Identifier: MIT
//
// PHASE 0 SKELETON. Proves: audio out, MIDI in, a few parameters, state save/restore
// (parameters by id + an extra-state block carrying a data-schema version).
// Phase 1 replaces the engine; parameter ids and order below are PERMANENT,
// new parameters are appended at the end of the enum.
//
// Signal path per voice:
//   osc A (left) + osc B (right, slightly detuned)  -> SVF low-pass (L, R)
//   -> amp ADSR (slow attack, long release) * velocity -> summed
// Master: DC blocker -> master gain (smoothed) -> soft clip -> outputs L/R.

#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/oscillator.h"
#include "dsp/svf.h"
#include "dsp/adsr.h"
#include "dsp/smoother.h"
#include "dsp/voice.h"
#include "dsp/onepole.h"

#include <cstring>

using namespace mpc::dsp;

class Nebula : public mpc::Plugin
{
public:
    // One entry per parameter, in addParam() order. Never reorder; append only.
    enum Params
    {
        kMaster,     // 0: master volume (host nudges param 0 on every load: harmless)
        kOsc1Wave,   // oscillator waveform
        kAttack,     // amp attack, up to 20 s
        kRelease,    // amp release, up to 30 s
        kCutoff,     // low-pass cutoff
        kReso,       // low-pass resonance
        kNumParams
    };

    // Version of the extra-state block (bump when its layout changes).
    static constexpr uint32_t kSchemaVersion = 1;

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Nebula";
        i.vendor = "KD";
        i.uniqueId = MPC_FOURCC('K', 'V', 'Z', 'T');   // must match "uid" in plugin.json
        i.version = 1000;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    Nebula() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        addParam(floatParam ("vol",      "Master",    -40.0f, 6.0f, -6.0f, "dB", 1));
        addParam(choiceParam("osc1wave", "Osc1 Wave", {"Sine", "Triangle", "Saw", "Square"}, 2));
        addParam(logParam   ("atk",      "Attack",    1.0f, 20000.0f, 2500.0f, "ms", 0));
        addParam(logParam   ("rel",      "Release",   10.0f, 30000.0f, 6000.0f, "ms", 0));
        addParam(logParam   ("cutoff",   "Cutoff",    40.0f, 18000.0f, 2200.0f, "Hz", 0));
        addParam(floatParam ("reso",     "Resonance", 0.0f, 90.0f, 15.0f, "%", 0));

        if (numParams() != kNumParams) mpc::log("Nebula: parameter count mismatch");

        addProgram("Init Nebula", {-6.0f, 2, 2500.0f, 6000.0f, 2200.0f, 15.0f});
        addProgram("Soft Glow",   {-6.0f, 1, 4000.0f, 9000.0f, 1500.0f, 10.0f});
    }

    // ----- lifecycle ----------------------------------------------------------
    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        for (auto& v : voices_)
        {
            v.oscA.setSampleRate(sampleRate); v.oscB.setSampleRate(sampleRate);
            v.filtL.setSampleRate(sampleRate); v.filtR.setSampleRate(sampleRate);
            v.env.setSampleRate(sampleRate);
        }
        dcL_.prepare(sampleRate); dcR_.prepare(sampleRate);
        master_.setTime(30.0f, sampleRate);
        cutoff_.setTime(60.0f, sampleRate);
        reset();
    }

    void reset() override
    {
        for (auto& v : voices_) { v.env.reset(); v.filtL.reset(); v.filtR.reset(); v.note = -1; }
        alloc_.reset();
        dcL_.reset(); dcR_.reset();
        master_.snap(dbToGain(get(kMaster)));
        cutoff_.snap(get(kCutoff));
        // Extra state staged by loadExtraState() (UI thread) is adopted here (audio thread).
        loadedSchema_ = stagedSchema_;
    }

    // ----- state --------------------------------------------------------------
    // Layout v1: "NEBX" magic, u32 schema version. Later phases append fields.
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        const char magic[4] = {'N', 'E', 'B', 'X'};
        out.insert(out.end(), magic, magic + 4);
        const uint32_t v = kSchemaVersion;
        for (int b = 0; b < 4; ++b) out.push_back((uint8_t)(v >> (8 * b)));
    }

    void loadExtraState(const uint8_t* data, size_t size) override
    {
        if (size < 8 || std::memcmp(data, "NEBX", 4) != 0) return;
        uint32_t v = 0;
        for (int b = 0; b < 4; ++b) v |= (uint32_t)data[4 + b] << (8 * b);
        stagedSchema_ = v;
    }

    // ----- audio --------------------------------------------------------------
    void process(mpc::ProcessContext& ctx) override
    {
        updateBlockSettings();

        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            if (ev.sampleOffset > pos) { render(ctx, pos, ev.sampleOffset); pos = ev.sampleOffset; }
            handleMidi(ev);
        }
        render(ctx, pos, ctx.numFrames);

        // Master: DC block, smoothed gain, soft clip (output safety).
        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        for (int i = 0; i < ctx.numFrames; ++i)
        {
            const float g = master_.process();
            const float l = softClip(sanitize(dcL_.process(L[i])) * g);
            const float r = R ? softClip(sanitize(dcR_.process(R[i])) * g) : l;
            L[i] = l;
            if (R) R[i] = r;
        }
    }

private:
    static constexpr int kNumVoices = 8;
    static constexpr int kChunk = 64;
    static constexpr int kCtrlInterval = 16;
    static constexpr float kDetuneCents = 7.0f;   // osc B detune for stereo width

    struct Voice
    {
        PolyBlepOsc oscA, oscB;
        SVF filtL, filtR;
        ADSR env;
        int note = -1;
        float velGain = 1.0f;
        int ctrl = 0;
    };

    int wave_ = 2;
    float reso_ = 0.15f;
    uint32_t stagedSchema_ = kSchemaVersion, loadedSchema_ = kSchemaVersion;

    void updateBlockSettings()
    {
        wave_ = getInt(kOsc1Wave);
        reso_ = clamp(get(kReso) * 0.01f, 0.0f, 0.9f);
        master_.setTarget(dbToGain(get(kMaster)));
        cutoff_.setTarget(clamp(get(kCutoff), 40.0f, 18000.0f));
        const float atk = get(kAttack), rel = get(kRelease);
        for (auto& v : voices_)
        {
            v.env.set(atk, 500.0f, 1.0f, rel);
            v.oscA.setWave(wave_); v.oscB.setWave(wave_);
        }
    }

    void handleMidi(const mpc::MidiEvent& ev)
    {
        if (ev.isNoteOn())
        {
            const int vi = alloc_.noteOn(ev.note(), ev.velocity());
            Voice& v = voices_[vi];
            const bool wasSounding = v.env.isActive();
            v.note = ev.note();
            v.velGain = 0.5f + 0.5f * (ev.velocity() / 127.0f);
            const float hz = alloc_.noteToHz((float)v.note);
            v.oscA.setFrequency(hz);
            v.oscB.setFrequency(hz * centsToRatio(kDetuneCents));
            if (!wasSounding) { v.oscA.resetPhase(); v.oscB.resetPhase(0.37f); v.filtL.reset(); v.filtR.reset(); }
            v.env.noteOn();
            v.ctrl = 0;
        }
        else if (ev.isNoteOff())
        {
            const int vi = alloc_.noteOff(ev.note());
            if (vi >= 0) voices_[vi].env.noteOff();
        }
        else if (ev.isAllNotesOff())
        {
            alloc_.allNotesOff([this](int vi) { voices_[vi].env.noteOff(); });
        }
    }

    void render(mpc::ProcessContext& ctx, int from, int to)
    {
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        while (from < to)
        {
            const int n = (to - from) < kChunk ? (to - from) : kChunk;
            for (int i = 0; i < n; ++i) cutBuf_[i] = cutoff_.process();
            for (int vi = 0; vi < kNumVoices; ++vi)
            {
                Voice& v = voices_[vi];
                if (!v.env.isActive()) continue;
                for (int i = 0; i < n; ++i)
                {
                    if ((v.ctrl++ % kCtrlInterval) == 0)
                    {
                        v.filtL.set(cutBuf_[i], reso_);
                        v.filtR.set(cutBuf_[i], reso_);
                    }
                    const float g = v.env.process() * v.velGain * 0.25f;
                    outL[from + i] += v.filtL.process(v.oscA.process(), 0) * g;
                    if (outR != outL) outR[from + i] += v.filtR.process(v.oscB.process(), 0) * g;
                }
                if (!v.env.isActive()) alloc_.voiceFinished(vi);
            }
            from += n;
        }
    }

    Voice voices_[kNumVoices];
    VoiceAllocator<kNumVoices> alloc_;
    Smoother master_, cutoff_;
    DCBlocker dcL_, dcR_;
    float cutBuf_[kChunk] = {0};
};

MPC_PLUGIN_ENTRY(Nebula)
