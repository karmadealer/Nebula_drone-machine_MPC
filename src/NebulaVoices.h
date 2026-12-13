// Nebula - the MIDI of a block (decoded here, played by the VoiceEngine) and the orchestration of the synthesis
// (start / release of a note, control tick, render; the sound itself is the VoiceSynth, NebulaVoiceSynth.h).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. Who plays which voice (HOLD, allocation,
// Express input): VoiceEngine (NebulaVoiceEngine.h), through Nebula::VoicePort; the synthesis: VoiceSynth,
// through Nebula::SynthPort.
#pragma once

// ---- Hold system and MIDI ----------------------------------------------------
inline void Nebula::handleHoldControls(const mpc::ProcessContext& ctx)
{
    if (under_) { bedHold(); return; }   // DUO: the BED has its own latch (NebulaDuo.h)
    VoicePort p{*this};
    vox_.holdControls(p, snap_.hold, ctx.transport.valid && ctx.transport.playing);
}

inline void Nebula::handleMidi(const mpc::MidiEvent& ev)
{
    if (under_) { bedEvent(ev); return; }    // DUO's BED
    {   // 1.79 Chord Pad (DUO's NEW CHORD, duoMidi() takes its taps while DUO runs): that note never plays
        const int pad = getInt(kChordPad);
        if (pad >= 0 && (ev.data[1] & 0x7F) == pad && (ev.isNoteOn() || ev.isNoteOff() || ev.status() == 0xA0)) return;
    }
    if (livePad(ev) || liveCc(ev)) return;   // Pad Notes / CC Map (Off: nothing consumed)
    if (ev.isNoteOn()) noteOn(ev.note() & 0x7F, ev.velocity());
    else if (ev.isNoteOff())
    {
        const int n = ev.note() & 0x7F;
        vox_.padUp(n);   // pad up: no stuck pressure
        noteOff(n);
    }
    else if (ev.isAllNotesOff()) allNotesOff();
    else if (ev.isPitchBend()) vox_.pitchBend(ev.pitchBend());
    else
    {
        handleExpress(ev);
        return;
    }
    publishHeld();
}

// Express: channel aftertouch (0xD0), poly aftertouch (0xA0, the loudest pressed pad wins) and
// CC 1 (mod wheel). Values only set targets; the movement smooths them.
inline void Nebula::handleExpress(const mpc::MidiEvent& ev)
{
    if (ev.isAftertouch()) vox_.chanPressure(ev.data[1]);
    else if (ev.status() == 0xA0) vox_.polyPressure(ev.data[1], ev.data[2]);
    else if (ev.isController() && ev.controller() == 1) vox_.modWheel(ev.controllerValue());
}

inline void Nebula::noteOn(int n, int vel)
{
    if (mod_.flySrc() != 0 && n == mod_.flyNote()) { mod_.requestFly(); return; }   // Flyby trigger note
    effects_.swellTrigger();   // Shim Mode Swell (ignored otherwise)
    VoicePort p{*this};
    vox_.noteOn(p, n, vel);
}

inline void Nebula::noteOff(int n)
{
    if (mod_.flySrc() != 0 && n == mod_.flyNote() && !vox_.keyDown(n)) return;   // Flyby trigger note
    VoicePort p{*this};
    vox_.noteOff(p, n);
}

// Transport stop, All Notes Off / All Sound Off.
inline void Nebula::allNotesOff()
{
    VoicePort p{*this};
    vox_.allNotesOff(p);
}

// The synthesis start of a note on the voice the engine chose (its note, velocity, gate and order set).
inline void Nebula::startSound(Voice& v, bool wasSounding)
{
    SynthPort p{*this};
    vox_.synth().start(vox_, p, v, wasSounding, vc_, mod_.frame());
}

inline void Nebula::releaseVoice(Voice& v, bool fade)
{
    vox_.synth().release(v, fade, vc_);
}

// ---- synthesis ---------------------------------------------------------------
// 1.12.2: ADSR::set() (3 exp per call) only when its arguments change; set() is a pure
// function of them, so skipping a repeat is exact. 1.35: + Decay, Sustain and the curves
// (Sustain 100 % makes the decay a single sample at 1.0 whatever its time: the 1.34 output).
inline void Nebula::setEnv(Voice& v, float rel) { VoiceSynth::setEnv(v, rel, vc_); }


// 1.41 binaural space, once per 32-sample chunk (after modTick() set the frame's pan): the bus pan becomes an
// azimuth (pan x 1.6, clamped: Gravity's +-0.35 swing = +-50 degrees, a Pan route at +-0.63 = the
// side). Woodworth's spherical head (radius 8.75 cm): the far ear hears the mid signal
// (a / c)(theta + sin theta) later (up to 0.66 ms) and through a head-shadow low-pass (20 kHz in front
// down to ~1.8 kHz at the side) a little quieter; the near ear a little louder. 3D Depth scales both.
// The render ramps the delays across the chunk (no zipper) and keeps the side signal as it is.
inline void Nebula::binTick()
{
    bin_.tick(binOn_, clamp(mod_.frame().pan1 * 1.6f, -1.0f, 1.0f), binDepth_, sr_, mod_.frame().rear);   // NebulaBinaural.h (1.44: shared with Nebula FX; 1.45: + rear)
}

inline void Nebula::controlTick()
{
    rhythmTick();   // 1.61: before the matrix (Steps source) and the layers (Euclid hits)
    modTick(true);
    // 1.53 Black Hole: only while it is (or was just) in use; Horizon 0 and no route = not called at all.
    if (bh_.on || bh_.knob > 0.0f || bh_.press || bh_.state != BhControl::kIdle || mod_.frame().cur[Move::kHorizon] != 0.0f) bhTick(true);
    binTick();    // 1.41
    vox_.prog().tick(vc_, music_, voiceClock());   // the chord progression
    if (extMod_) applyExtMod();   // 1.36: routes to Texture / Water / Strum / Pulse
    starTick();
    waterTick();   // 1.22: touches no audio (the stage renders only while it runs)
    if (layers_.cosmos().onT || layers_.cosmos().needsRun()) cosTick();   // 1.62 Cosmos: not called at all while off and silent
    if (layers_.sky().endT > 0.0f || layers_.sky().satT > 0.0f || layers_.sky().needsRun()) skyTick();   // 1.64: likewise
    if (layers_.city().onT || layers_.city().needsRun()) cityTick();   // 1.67 City: likewise
    evolveTick(true);
    if ((clock_ % kFxTick) == 0)
    {
        layoutUnison();
        harmonyTick();
        fxRing_[(clock_ / kFxTick) & (kRing - 1)] = fxMod_;
        colourSnapshot(colRing_[(clock_ / kFxTick) & (kRing - 1)]);
        stageModSnapshot();
    }
    SynthPort p{*this};
    vox_.synth().tick(vox_, p, vc_, mod_.frame(), ctrlCoef_, fadeStep_);
}

inline void Nebula::render(mpc::ProcessContext& ctx, int from, int to)
{
    float* outL = ctx.outputs[0];
    float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
    while (from < to)
    {
        const int phase = (int)(clock_ % (uint64_t)kChunk);
        if (phase == 0) controlTick();
        int n = kChunk - phase;
        if (n > to - from) n = to - from;
        SynthPort p{*this};
        vox_.synth().renderVoices(vox_, p, vc_, outL, outR, from, n, phase);
        if (stars_.active) renderStars(outL, outR, from, n, phase);


        vox_.synth().renderNoise(outL, outR, from, n);

        // The bus generators (LayerEngine): Water, Cosmos, Sky, City, Black Hole, each skipped
        // entirely while it is off and silent.
        layers_.renderGenerators(outL, outR, from, n, phase);
        // 1.37 Follow source: the bus level, summed sample by sample (the same whatever the block).
        if (mod_.followOn()) mod_.follow(outL, outR, from, n);

        const ModFrame& mf = mod_.frame();   // the movement stage of this chunk
        // 1.41 Binaural: the movement stage in 3D (width and the Flyby swell as below; the pan as
        // an azimuth through binTick()'s ear delays and head shadow). Runs whenever Binaural is On.
        if (binOn_ && outR != outL)
        {
            const float dw = (mf.wid1 - mf.wid0) / (float)kChunk, dg = (mf.gain1 - mf.gain0) / (float)kChunk;
            bin_.begin((float)kChunk);
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                const float w = mf.wid0 + dw * t, g = mf.gain0 + dg * t;
                const float l = outL[from + i], r = outR[from + i];
                const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * w;
                float ear[2];
                bin_.ear(m, t, ear);
                outL[from + i] = (ear[0] + sd) * g;
                outR[from + i] = (ear[1] - sd) * g;
            }
        }
        // Movement bus stage: pan, width (M/S) and the Flyby level swell, ramped per sample
        // by absolute position in the chunk. Skipped entirely when neutral.
        else if (mf.pan0 != 0.0f || mf.pan1 != 0.0f || mf.wid0 != 1.0f || mf.wid1 != 1.0f
            || mf.gain0 != 1.0f || mf.gain1 != 1.0f)
        {
            const float dp = (mf.pan1 - mf.pan0) / (float)kChunk, dw = (mf.wid1 - mf.wid0) / (float)kChunk;
            const float dg = (mf.gain1 - mf.gain0) / (float)kChunk;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                const float p = mf.pan0 + dp * t, w = mf.wid0 + dw * t, g = mf.gain0 + dg * t;
                if (outR == outL) { outL[from + i] *= g; continue; }
                const float l = outL[from + i], r = outR[from + i];
                const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * w;
                outL[from + i] = (m + sd) * std::sqrt(1.0f - p) * g;
                outR[from + i] = (m - sd) * std::sqrt(1.0f + p) * g;
            }
        }
        from += n;
        clock_ += (uint64_t)n;
    }
}

// The looper on the bus (LayerEngine::inserts() calls it between Colour and Grain): records the bus here and
// plays the take back into it, so the loop goes through the cloud, the strings and the FX. Skipped while idle.
inline void Nebula::loopStage(float* L, float* R, int n)
{
    const ParamSnapshot::Bus& bus = snap_.bus;
    const bool on = bus.loopOn, btn = bus.loopRec;
    looper_.set(on, clamp(bus.loopLvl * 0.01f, 0.0f, 1.0f), clamp(bus.loopSpeed * 0.01f, 0.25f, 2.0f), bus.loopRev);
    const bool press = btn != lastLoopBtn_;
    if (!on) loopNoAuto_ = false;
    // Loop On with nothing recorded records a take first (not after a project load: the
    // take is not in the project; turn Loop off and on, or press LOOP REC).
    const bool first = on && !loopNoAuto_ && looper_.state() == Looper::kEmpty;
    lastLoopBtn_ = btn;
    // The take buffer is made by the looper's worker on first use; here only a request
    // flag (atomic). A press waits for it ("Loading"), then records as before.
    if (press) { loopPressPending_ = true; looper_.retry(); }
    if (on || loopPressPending_) looper_.request();
    if (looper_.failed()) loopPressPending_ = false;
    if ((loopPressPending_ || first) && looper_.ready())
    {
        loopPressPending_ = false;
        static const int kBars[5] = {1, 2, 4, 8, 16};
        const double bpb = beatsPerBar_ > 0.0 ? beatsPerBar_ : 4.0;
        const double bpm = ppqPerSample_ > 0.0 ? ppqPerSample_ * 60.0 * (double)sr_ : 120.0;
        const double lenS = (double)kBars[clamp(bus.loopBars, 0, 4)] * bpb * 60.0 / bpm * (double)sr_;
        int barIn = -1;
        if (starSong_ && ppqPerSample_ > 0.0)
        {
            const double next = std::ceil(blockPpq_ / bpb - 1.0e-9) * bpb;
            barIn = (int)std::lround((next - blockPpq_) / ppqPerSample_);
        }
        looper_.arm((int)std::lround(lenS), barIn);
    }
    if (looper_.needsRun() && R != L) looper_.process(L, R, n);
    loopStateSnap_.store(looper_.loading() && (loopPressPending_ || first) ? 5 : looper_.failed() && on ? 6 : (int)looper_.state(), std::memory_order_relaxed);
    // The screen read "Loading" and the buffer is there (or failed): one display update
    // so the MPC re-reads the text (it does not by itself). One atomic load per block otherwise.
    if (loadShown_.load(std::memory_order_relaxed) && !looper_.loading()
        && loadShown_.exchange(false, std::memory_order_relaxed)) requestDisplayUpdate();
}

// The pitch a voice plays, for the Texture source that follows it (its Key pitch modes).
inline float Nebula::texKeyHz(const Voice& v) const
{
    float c = vox_.synth().wow() + vox_.bend() + v.tune + mod_.frame().cents + vox_.prog().cents() + v.dia;
    if (bh_.cents != 0.0f) c += bh_.cents;   // 1.53 redshift
    if (v.gl != 0.0f) c += v.gl;           // 1.74 BED
    return v.baseHz * std::exp2(c / 1200.0f);
}
