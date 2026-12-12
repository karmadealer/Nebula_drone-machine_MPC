// Nebula - ambient drone machine for the MPC, by KD.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// The plugin class: the host's calls, the engines it owns and the order a block runs in. Parameter ids and order
// are PERMANENT; new parameters are appended at the end (NebulaParams.h).
//
//   Nebula (mpc::Plugin)   host, life cycle, the render order (processBlock(), controlTick(), render())
//    +- ParamSnapshot      read once per block from the host parameters (NebulaParams.h, NebulaTypes.h)
//    +- ProgramBank        the factory programs (NebulaPrograms.h) + Mutator (MUTATE, its history, the locks)
//    +- StateCodec         the NEBX extra state, schema, migrations (NebulaStateCodec.h, NebulaState.h)
//    +- LiveEngine         scenes, Journey, set list, Quantize, mutes, Swell In / FADE OUT, Safety, pads, CC
//    +- ModulationEngine   evolution, LFOs, mod matrix, sources, Gravity / Flyby, macros -> ModFrame
//    +- VoiceEngine        HOLD, allocation, oscillators, voice filter, envelopes, chord / strum / arp
//    +- LayerEngine        Water, Cosmos, Sky, City, Black Hole + the inserts Colour, Grain, Strings
//    `- EffectsEngine      Pulse / step gate -> tape -> Ensemble -> Delay -> Reverb -> Freeze -> Mono -> Limiter
//
// The architecture and its rules: ARCHITECTURE.md. The feature notes that used to open this file (signal flow,
// Hold system, evolution, harmony, every feature since): docs/engine-notes.md. The member functions are defined in
// the headers included after the class (NebulaSetup.h, NebulaState.h, NebulaControls.h, NebulaControlTicks.h,
// NebulaVoices.h, NebulaDuo.h); the engines are their own headers.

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
#include "NebulaEvolve.h"
#include "NebulaHarmony.h"
#include "NebulaMove.h"
#include "NebulaStars.h"
#include "NebulaColour.h"
#include "NebulaMorph.h"
#include "NebulaGrain.h"
#include "NebulaSpectral.h"
#include "NebulaStrings.h"
#include "NebulaTexture.h"
#include "NebulaWater.h"        // 1.22: Water stage
#include "NebulaMono.h"         // 1.25: Mono Bass
#include "NebulaPulse.h"        // 1.26: Pulse
#include "NebulaRhythm.h"       // 1.61: step gate, ducking, Euclidean layers, Steps source
#include "NebulaCosmos.h"       // 1.62: Cosmos stage (whistlers, chorus, pulsar, hiss, static)
#include "NebulaSky.h"          // 1.64: Endless (Shepard-Risset) and Satellite (slow melodic line)
#include "NebulaCity.h"         // 1.67: City stage (street beds and events)
#include "NebulaEnv.h"          // 1.35: amp envelope (Decay / Sustain / curves)
#include "NebulaLoop.h"         // 1.40: looper / resampler
#include "NebulaBinaural.h"     // 1.41 binaural space (1.44: a shared header)
#include "NebulaSources.h"      // 1.37 Chaos / Walk maths (1.44: a shared header)
#include "NebulaBlackHole.h"    // 1.53 Black Hole layers (darkening, accretion disk, Hawking sparks)
#include "NebulaSounds.h"       // 1.73: the SOUNDS page (programs by type)
#include "NebulaDuoLead.h"      // 1.75 DUO: progressions, Follow, pairs
#include "NebulaText.h"         // 1.21: talking value texts (formatValue only)
#include "NebulaTypes.h"        // ParamSnapshot, FxControls, the grids
#include "NebulaEffects.h"      // EffectsEngine: the bus effects
#include "NebulaLayers.h"       // LayerEngine: the bus generators and the inserts
#include "NebulaParams.h"       // the parameter ids (NebulaParamIds)
#include "NebulaProgramBank.h"   // the factory programs (data: NebulaPrograms.h)
#include "NebulaStateCodec.h"    // the extra-state format, schema, migrations
#include "NebulaMutator.h"       // MUTATE, its history, the press guard
#include "NebulaLive.h"          // LiveEngine: scenes, journey, set list, quantize, mutes, swell / fade, safety, pads
#include "NebulaModulation.h"    // ModulationEngine: mod matrix, sources, Express, macros, POWER, Flyby
#include "NebulaCpuGuard.h"      // CpuGuard: the CPU Guard's timing
#include "NebulaVoiceEngine.h"   // VoiceEngine: the voices, HOLD, allocation, Express input

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <utility>

using namespace mpc::dsp;
using namespace nebula;

class Nebula : public mpc::Plugin, public NebulaParamIds
{
public:
    // The parameter ids and their layout: NebulaParamIds (NebulaParams.h).

    enum HoldMode { kModeNormal = VoiceEngine::kModeNormal, kModeLatch = VoiceEngine::kModeLatch,
                    kModeDrone = VoiceEngine::kModeDrone, kModeLayer = VoiceEngine::kModeLayer };

    // The extra-state format, its schema version and the migrations of older projects: StateCodec
    // (NebulaStateCodec.h).

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Nebula";
        i.vendor = "KD";
        i.uniqueId = MPC_FOURCC('K', 'V', 'Z', 'T');   // must match "uid" in plugin.json
        i.version = 8811;   // 1.78.11 (1*1000 + 78*100 + 8, monotonic)
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    // Defined in NebulaSetup.h.
    explicit Nebula(Nebula* top = nullptr);   // 1.74: the second engine of DUO (top = the instance that owns it)
    ~Nebula() override;

    // 1.77: the host's calls (NebulaDuo.h): parameters, texts and programs go to the engine shown on the screen.
    static AEffect* create(audioMasterCallback host);

    // ----- lifecycle ----------------------------------------------------------
    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        std::unique_lock<std::mutex> lk(bedM_, std::defer_lock);
        if (!inner_) lk.lock();   // 1.77: the worker may be making an engine
        sr_ = (float)sampleRate;
        guard_.reset();   // unthinned
        vox_.filter().invalidate();   // rate-dependent caches (the voice filter's: shared low-pass, filter 2)
        for (auto& v : vox_)
        {
            v.fl.setSampleRate(sampleRate); v.fr.setSampleRate(sampleRate);
            v.env.setSampleRate(sampleRate);
            v.envAtk = v.envRel = -1.0f;    // coefficients depend on the rate: set() again
        }
        vox_.synth().prepare(sampleRate);   // the noise filters, the tuning glide, the noise tone set again
        effects_.prepare(sampleRate);   // the bus effects (their lines are allocated here, never in process())
        layers_.prepare(sr_, grainRing_, strRing_);   // the layers (their lines are allocated here, never in process())
        looper_.prepare(sr_, getBool(kLoopOn));   // 1.51.1: the take buffer only with Loop On, else on first use (worker; NebulaLoop.h)
        // 1.20: Texture files decoded / resampled here (only when the rate changed), never in process().
        if (!inner_) texBank_.load(sr_);   // 1.74: the second engine plays the outer instance's files
        vox_.synth().tex().prepare(sr_);
        vox_.filter().prepare(sr_, kMaxVoices);   // the comb lines of the voice filter (allocated here, never in process())
        for (auto& v : vox_) { v.tx.h[0].d = nullptr; v.tx.h[1].d = nullptr; }
        ctrlCoef_ = 1.0f - std::exp(-(float)kChunk / (0.03f * sr_));    // ~30 ms glide at chunk rate
        vc_.driftCoef = 1.0f - std::exp(-(float)kChunk / (1.5f * sr_));    // ~1.5 s drift glide
        driftCoef0_ = vc_.driftCoef;                                         // 1.53: Black Hole time dilation scales it
        bhCoef_ = 1.0f - std::exp(-(float)kChunk / (0.1f * sr_));       // 1.53: ~0.1 s horizon glide
        bhCentsCoef_ = 1.0f - std::exp(-(float)kChunk / (0.3f * sr_));  // 1.53: ~0.3 s redshift glide
        fadeStep_ = (float)kChunk / (1.5f * sr_);
        starKill_ = std::exp(-6.9078f / (0.025f * sr_));                // stolen star: -60 dB in 25 ms
        morph_.prepare(sr_, kFxTick);
        live_.prepare(sr_);   // the Safety's time constants
        mod_.prepare(sr_);    // the movement's slews and glides
        hardResetPending_ = true;
        reset();
        if (!inner_) duoPrepare();   // 1.74
    }

    void reset() override
    {
        // A state load in progress (UI thread) re-arms the reset when it ends: wait for it, so a
        // program selected inside loadExtraState() is never mistaken for a program change.
        if (loadingState_.load(std::memory_order_acquire) && !hardResetPending_) return;
        // 1.77: the worker is making this engine anew (the outer instance resting under DUO): it resets it itself.
        if (!inner_ && !hardResetPending_ && making_.load(std::memory_order_acquire) == this) return;
        fxc_.mixLegacy = true; macroSettledPrev_ = false;   // 1.50.3: see the mix ramps (EffectsEngine::process())
        const uint32_t seq = stagedSeq_.load(std::memory_order_acquire);
        const bool newState = seq != adoptedSeq_;
        const bool hardReset = hardResetPending_;   // 1.60 (liveReset below)
        if (newState) adoptEvoState();   // before targets are computed

        if (hardResetPending_)
        {
            hardResetPending_ = false;
            for (auto& v : vox_) { v.env.reset(); v.fl.reset(); v.fr.reset(); v.f2l.reset(); v.f2r.reset(); v.note = -1; v.gate = v.held = false; v.role = -1; v.gl = v.glLen = v.oc1 = v.oc2 = 0.0f; }
            vox_.clearKeys();
            clock_ = 0;
            morph_.snap(get(kMorph) * 0.01f, getInt(kMorphTgt), clock_);   // 1.14: no glide on open
            readParams(nullptr);   // targets first, so the FX resets below start at them
            mod_.resetLanes();   // the evolution lanes start where they are, no recall glide
            // The movement: no Flyby pass, the slews from the next tick, the sources from their start (unless this
            // reset adopted a project that saved them).
            mod_.hardReset(newState && stagedHasSrc_);
            vox_.prog().reset();   // the chord progression: no step, at the root
            for (auto& v : vox_) { v.dia = v.diaT = 0.0f; for (auto& s : v.slots) s.dia = s.diaT = 0.0f; }
            for (auto& sv : stars_) sv = Stars::Voice();
            starLast_ = (int64_t)std::floor(star_.pos);
            starSrc_ = 0;
            starLvl_ = starLvlT_; starA0_ = starA1_ = starLvl_;
            modTick(false);
            bhState_ = kBhIdle; bhC_ = bhC0_ = bhP_ = 0.0f; bhPress_ = false; layers_.blackHole().reset();   // 1.53
            bhStateSnap_.store(-1, std::memory_order_relaxed);
            bhTick(false);   // 1.53: the horizon at its value (no glide on open)
            evolveTick(false);
            layoutUnison();
            harmonyTick();
            snapControls();
            vox_.synth().resetNoise();
            layers_.colour().reset(); colourSnapshot(colRing_[(clock_ / kFxTick) & (kRing - 1)]); layers_.colour().snap();
            stageModSnapshot();   // 1.19: Grain / Strings modulation as it is now (modTick above)
            layers_.grain().reset(); layers_.grain().snap(clock_);
            layers_.strings().reset(); layers_.strings().snap(clock_);
            vox_.synth().tex().reset();   // 1.20: mix at its value (no glide on open), scan from 0
            // 1.31 filter: at its settings, no crossfade; comb lines cleared.
            vox_.filter().reset(vc_);   // the voice filter at its configuration, no crossfade
            subStep_ = f1Step_ = f2Step_ = shStep_ = 0;   // 1.55 (the next control tick sets them from the routes)
            vox_.filter().clearComb();
            layers_.resetGenerators();   // Water at its levels (noise reseeded); Cosmos, Sky, City silent until the next note
            mod_.resetTide();   // the Tide from its start
            rhyFiredK_ = INT64_MIN; rhyFire_ = false; seqK_ = INT64_MIN; seqVal_ = seqT_ = 0.0f;   // 1.61
            vox_.strum().reset(vox_);
            // The bus effects at their controls, silent (the shared output stage of DUO's two engines stays).
            fillBus(snap_.bus);
            effects_.hardReset(fxc_, snap_.bus, fxMod_, dbToGain(pv(kMaster)), !engOnly_);
            vox_.resetHold(getBool(kHold), getInt(kHoldMode));
        }
        else if (!newState)
        {
            // Program change: keep HOLD, its mode and the drone; everything else glides.
            set(kHold, vox_.holdLatched() ? 1.0f : 0.0f);
            set(kHoldMode, (float)vox_.holdModeSeen());
            // 1.74: with DUO on the key (Root, Scale, Tuning, Planet) is the player's, so SOLO and BED stay together.
            if (duoKeyOk_ && getBool(kDuo))
                for (int k = 0; k < 4; ++k) values_[(size_t)kDuoKey[k]]->store(duoKeyN_[k], std::memory_order_relaxed);
        }
        // Edge-triggered buttons: a program change or state load is not a press.
        vox_.seeRelease(getBool(kReleaseBtn));
        lastCapBtn_ = getBool(kCapture);
        lastRecBtn_ = getBool(kRecall);
        lastReEvoBtn_ = getBool(kReEvolve);
        lastFlyBtn_ = getBool(kFlyBtn);
        lastLoopBtn_ = getBool(kLoopRec);   // 1.40
        lastColBtn_ = getBool(kCollapse); bhPress_ = false;   // 1.53
        if (newState) { loopNoAuto_ = getBool(kLoopOn); loopPressPending_ = false; }   // a project's Loop On never records by itself
        mod_.dropRequests();   // CAPTURE, RECALL, RE-EVOLVE, FLYBY

        if (newState)
        {
            adoptedSeq_ = seq;
            const int mode = getInt(kHoldMode);
            if (!inner_ && setSt_.load(std::memory_order_acquire) == 3) soloE().bedRole(false);   // 1.77: a project in the middle of SET AS BED
            if (!under_ && getBool(kHold) && mode != kModeNormal && stagedCount_ > 0)
            {
                releaseHeld();
                for (int i = 0; i < stagedCount_; ++i) startVoice(stagedNotes_[i], stagedVels_[i], true);
                vox_.adoptHeld(mode);
            }
            publishHeld();
        }
        // 1.60: an opened instance / a loaded project starts still (no glide, journey or fade); a program
        // change stops the journey and, with Seamless, glides from the sound before it.
        {   // 1.77: a preset for one engine of DUO: the shared output stage goes on
            const bool was = engOnly_;
            if (newState && keepG_.exchange(false, std::memory_order_acq_rel)) engOnly_ = true;
            liveReset(hardReset || newState);
            engOnly_ = was;
        }
        publishEvo();
        // 1.13.1: the loaded state is now live; saveExtraState() reads the published snapshot again.
        if (newState && stagedSeq_.load(std::memory_order_acquire) == seq) loadedPending_.store(false, std::memory_order_release);
    }

    // Defined in NebulaState.h.
    void saveExtraState(std::vector<uint8_t>& out) override;

    void loadExtraState(const uint8_t* data, size_t size) override;

    void parameterChanged(int index, float plain) override;

    bool formatValue(int index, float plain, std::string& out) override;
    bool formatPlain(int index, float plain, std::string& out);   // 1.50: the texts before the telling words

    // ----- audio --------------------------------------------------------------
    void process(mpc::ProcessContext& ctx) override
    {
        // 1.49 CPU Guard: Off (and nothing thinned) = no timing, the 1.48 path.
        const int gs = clamp(getInt(kCpuGuard), 0, 3);
        if (guard_.idle(gs)) { processMorph(ctx); return; }
        const auto t0 = std::chrono::steady_clock::now();
        processMorph(ctx);
        const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        GuardPort p{*this};
        guard_.update(p, gs, dt, ctx.numFrames, sr_);
    }

    // The block (1.14 Morph pieces or whole), as process() before 1.49.
    void processMorph(mpc::ProcessContext& ctx)
    {
        // 1.14: while Morph glides (or its target crossfades) the block runs in pieces that end
        // on the absolute 128-sample grid, so the morphed values change at the same samples
        // whatever the host's block size (every parameter is read once per piece). Otherwise
        // (Morph still): the whole block at once, the 1.13.3 path (bit-exact at Morph 0).
        // 1.60: likewise while a scene / program glide, a journey, a mute fade or a bar-quantized action runs.
        // 1.74: likewise while DUO runs (duoPiece(): the engines render piece by piece).
        const bool duo = duoRuns();
        if (duo != duoRun_) { duoRun_ = duo; if (!duo) duoKey_ = duoKeyOk_ = false; }
        if (!duo) if ((!morph_.moving(get(kMorph) * 0.01f, getInt(kMorphTgt)) && !liveMoving()) || ctx.numFrames <= kFxTick - (int)(clock_ % kFxTick))
        { processBlock(ctx); return; }
        const int n = ctx.numFrames;
        const double ppqPerSample = ctx.transport.tempoValid && ctx.transport.bpm > 1.0 ? ctx.transport.bpm / 60.0 / ctx.sampleRate : 0.0;
        int e = 0;
        for (int o = 0; o < n; )
        {
            const int m = std::min(n - o, kFxTick - (int)((duo ? soloE().clock_ : clock_) % kFxTick));
            mpc::ProcessContext sub = ctx;
            float* outs[2] = {ctx.outputs[0] + o, ctx.numOutputs > 1 ? ctx.outputs[1] + o : ctx.outputs[0] + o};
            sub.outputs = outs;
            sub.inputs = nullptr; sub.numInputs = 0;   // instrument: no audio input
            sub.numFrames = m;
            int k = 0;
            while (e < ctx.numMidiEvents && (ctx.midi[e].sampleOffset < o + m || o + m >= n) && k < kMaxMidiEvents)
            {
                subMidi_[k] = ctx.midi[e];
                subMidi_[k].sampleOffset = std::max(0, std::min(m - 1, ctx.midi[e].sampleOffset - o));
                ++k; ++e;
            }
            sub.midi = subMidi_; sub.numMidiEvents = k;
            if (o > 0)
            {
                sub.transport.samplePos = ctx.transport.samplePos + (double)o;
                if (ctx.transport.ppqValid) sub.transport.ppqPos = ctx.transport.ppqPos + (double)o * ppqPerSample;
            }
            if (duo) duoPiece(sub); else processBlock(sub);
            o += m;
        }
    }

    // One block, or one piece of a block while Morph moves (see process()).
    void processBlock(mpc::ProcessContext& ctx)
    {
        // 1.60 live performance first: glides write their values for this piece, bar-quantized actions fire.
        liveTick(ctx);
        // 1.14: the Morph amount / target follow their parameters on the 128-sample grid.
        morph_.advance(*this, get(kMorph) * 0.01f, getInt(kMorphTgt), clock_);
        readParams(&ctx);
        {   // 1.53 COLLAPSE: every press (a change of the switch) acts at the next control tick.
            // 1.60: with Quantize while the MPC plays, at the next bar line (liveTick()).
            const bool cb = snap_.buttons.collapse;
            if (cb != lastColBtn_) { lastColBtn_ = cb; if (liveWaits()) live_.collapseLater(); else bhPress_ = true; }
        }
        handleHoldControls(ctx);
        handleEvoControls();

        blockClock_ = clock_;
        rhyQ0_ = starSong_ ? blockPpq_ : rhyFree_;   // 1.61: the rhythm grid at this block's first sample
        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            if (ev.sampleOffset > pos) { render(ctx, pos, ev.sampleOffset); pos = ev.sampleOffset; }
            evPos_ = ev.sampleOffset;   // 1.60 Swell In: where in the block a note starts
            handleMidi(ev);
        }
        render(ctx, pos, ctx.numFrames);

        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;

        // The bus parameters as they are after the block's events (Pad Notes / CC Map may have written them).
        fillBus(snap_.bus);
        const ParamSnapshot::Bus& bus = snap_.bus;

        // Bus EQ: Low Cut, Air (EffectsEngine).
        effects_.eq(L, R, n, fxc_);

        // The inserts (LayerEngine): Colour -> looper -> Grain -> Strings, each skipped while idle.
        layers_.inserts(L, R, n, blockClock_, colRing_, [this](float* l, float* r, int m) { loopStage(l, r, m); });

        // The bus effects: Step Gate / Duck, Pulse, tape, Ensemble, Delay, Reverb, Mono Bass, master, limiter
        // (EffectsEngine). FADE OUT and Safety act between the master and the limiter.
        {
            EffectsEngine::Block b;
            b.clock = blockClock_;
            b.gridQ0 = rhyQ0_;
            b.ppqPerSample = ppqPerSample_;
            b.songPpq = starSong_ ? blockPpq_ : -1.0;
            b.stepBeats = rhyBeats_;
            b.grid = &rhy_;
            b.fxRing = fxRing_;
            b.pulseRing = pulseRing_;
            b.pulseRoute = pulseExt_;
            b.bare = bare_;
            effects_.process(L, R, n, fxc_, bus, b, [this](float& l, float& r) { if (live_.outRuns()) live_.outSample(l, r); });
        }
        {   // the rhythm grid runs on
            const double qps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
            rhyFree_ = rhyQ0_ + (double)n * qps;
            if (rhyFree_ >= 1.0e9) rhyFree_ -= 1.0e9;
        }
        if (live_.outRuns() && !bare_) liveOutEnd();
        publishEvo();
    }

private:
    // The looper on the bus (LayerEngine::inserts() calls it between Colour and Grain): records the bus here and
    // plays the take back into it, so the loop goes through the cloud, the strings and the FX. Skipped while idle.
    void loopStage(float* L, float* R, int n)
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

    static constexpr int kMaxVoices = VoiceEngine::kMaxVoices;
    static constexpr int kMaxUni = VoiceEngine::kMaxUni;
    static constexpr int kEcoUni = 3;          // 1.9 Quality Eco: unison cap
    enum Quality { kQEco = 0, kQNormal, kQHigh };
    static constexpr int kMaxHeld = VoiceEngine::kMaxHeld;
    static constexpr int kChunk = NebulaGrid::kChunk;     // control-rate interval in samples (absolute grid)
    static constexpr int kFxTick = NebulaGrid::kFxTick;   // unison layout + FX update interval (absolute grid)
    static constexpr int kRing = NebulaGrid::kRing;       // FX ticks remembered within a block (4096 samples)
    static constexpr int kLanes = 8;
    static constexpr int kPubMod = 16;         // publish words 16..25 live ModState, 26..35 captured
    static constexpr int kPubStar = 36;        // words 36..37 live star clock, 38..39 captured
    static constexpr int kPubWater = 40;       // 1.36: words 40..41 live Water clock, 42..43 captured
    static constexpr int kPubSrc = 44;         // 1.44: words 44..54 live SrcState, 55..65 captured, 66 captured flag
    static constexpr int kSrcWords = ModulationEngine::kSrcWords;
    static constexpr int kPubWords = 67;
    static constexpr size_t kSrcBytes = ModulationEngine::kSrcBytes;   // one SrcState in the extra state
    static constexpr size_t kModBytes = ModulationEngine::kModBytes;   // one ModState in the extra state
    static constexpr int kModGain = ModFrame::kGain;   // extra destination: the bus level (Flyby swell)
    static constexpr int kModN = ModFrame::kN;
    static constexpr uint32_t kBaseSeed = EvoLanes::kBaseSeed;
    static constexpr float kVoiceGain = VoiceControls::kVoiceGain;
    static constexpr float kStarGain = 0.3f;   // star level at Star Level 100 %
    static constexpr int kSlots = VoiceEngine::kSlots;   // chord-tone slots per voice (4 sounding + 2 fading)
    static constexpr double kHarmSeg = 2.0;    // harmony step length in evolution segments

    struct StarState { double pos = 0.0; };
    // The modulator phases and the sources' state (ModulationEngine, NebulaModulation.h).
    using ModState = ModulationEngine::ModState;
    using SrcState = ModulationEngine::SrcState;

    // A voice and one of its chord tones: data of the VoiceEngine (NebulaVoiceEngine.h).
    using Slot = VoiceEngine::Slot;
    using Voice = VoiceEngine::Voice;

    // MUTATE (Mutator, NebulaMutator.h): the parameters through this port, live (see the Mutator's notes).
    struct MutPort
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
    // A press, inside the guard. An example on trial is not part of the sound that mutates; the host re-reads
    // names / values once per press.
    void mutate() { exOff(); MutPort p{*this}; mut_.press(p); requestDisplayUpdate(); }
    Mutator mut_;

    // Defined in NebulaParams.h: the parameters (constructor) and the snapshot of one block (readParams()).
    void defineParams();
    void defineLateParams();
    static std::vector<std::string> modDests();
    void fillSnapshot(ParamSnapshot& s) const;
    void fillBus(ParamSnapshot::Bus& b) const;   // the bus group alone (again after the block's events)
    ParamSnapshot snap_{};   // the parameters of the current block (audio thread, and reset())

    // Defined in NebulaControls.h.
    void readParams(const mpc::ProcessContext* ctx);

    void applyMacros(int frames);

    void layoutUnison();

    // Defined in NebulaControlTicks.h (the hash: in Nebula.cpp, after the class).
    void handleEvoControls();

    uint32_t soundHash() const;
    uint32_t soundHashCached();

    void evolveTick(bool advance);

    // Defined in NebulaState.h.
    void publishEvo();
    void readPub(uint32_t* w) const;
    static void packEvo(const EvoState& e, uint32_t* w);
    static void readEvo(const uint8_t* p, EvoState& e);

    void adoptEvoState();

    // Defined in NebulaControlTicks.h.
    void modTick(bool advance);   // the ModulationEngine's tick, with what it gets from Nebula

    void starTick();

    void starTrigger(int64_t k, float lvl = 1.0f, bool euc = false);   // 1.61: + level, Euclid hit (no Star Density)

    void renderStars(float* outL, float* outR, int from, int n, int phase);

    void waterTick();

    void harmonyTick();

    void colourSnapshot(Colour::Tick& t);

    void assignTones(Voice& v, bool snapNow);

    void snapControls();

    // The voices, HOLD, allocation and the Express input (VoiceEngine, NebulaVoiceEngine.h). The engine asks for
    // the live HOLD / Hold Mode, DUO's chosen voice, the Voices limit, and the synthesis start / release of a note
    // through this port, at the moment the note plays.
    struct VoicePort
    {
        Nebula& n;
        VoiceEngine::Hold hold() const { return {n.getBool(kHold), n.getInt(kHoldMode)}; }
        int forced() const { return n.bedAlloc_; }
        int limit() const { return n.voiceLimit_; }
        void sound(Voice& v, bool wasSounding) { n.startSound(v, wasSounding); }
        void release(Voice& v, bool fade) { n.releaseVoice(v, fade); }
    };
    // The synthesis (VoiceSynth, NebulaVoiceSynth.h) reaches the rest of Nebula through this port.
    struct SynthPort
    {
        Nebula& n;
        float bhCents() const { return n.bhCents_; }
        void bedGlide(Voice& v) { n.bedGlide(v); }
        float texKeyHz(const Voice& v) const { return n.texKeyHz(v); }
        void assignTones(Voice& v, bool snapNow) { n.assignTones(v, snapNow); }
        float swellMs() { return n.swellMs(true); }
        VoiceClock clock() const { return n.voiceClock(); }
        float human() const { return n.rhy_.human; }
        static float wowValue(float wow, float wowPh, float flPh) { return ModulationEngine::wowValue(wow, wowPh, flPh); }
        const TextureBank& bank() const { return n.texShare_ ? *n.texShare_ : n.texBank_; }
    };
    VoiceEngine vox_;
    void startVoice(int n, int vel, bool held) { VoicePort p{*this}; vox_.start(p, n, vel, held); }
    void releaseHeld() { VoicePort p{*this}; vox_.releaseHeld(p); }
    void publishHeld() { vox_.publishHeld(); }
    float pressureTarget() const { return vox_.pressure(prsCurve_); }

    // Defined in NebulaVoices.h: the MIDI of a block (decoded here, into the engine) and the synthesis.
    void handleHoldControls(const mpc::ProcessContext& ctx);

    void handleMidi(const mpc::MidiEvent& ev);

    void handleExpress(const mpc::MidiEvent& ev);

    void noteOn(int n, int vel);

    void noteOff(int n);

    void allNotesOff();

    void startSound(Voice& v, bool wasSounding);   // a note on a voice the engine chose

    void releaseVoice(Voice& v, bool fade);

    void setEnv(Voice& v, float rel);

    void controlTick();

    void render(mpc::ProcessContext& ctx, int from, int to);

    // ---- state -----------------------------------------------------------------
    float sr_ = 44100.0f;
    bool hardResetPending_ = true;

    // Per-block values and control-rate state.
    int voiceLimit_ = 8;
    float lfoInc_ = 0.0f;
    VoiceControls vc_;   // the voices' synthesis controls of this block (readParams(), the routes, the evolution, the layout)
    FxControls fxc_;   // the effects' controls of this block (readParams(), the macros, the Black Hole, the routes)
    float ctrlCoef_ = 0.05f;
    // Harmony & tuning.
    int chordIdx_ = 0, voicing_ = 0, chordOct_ = 0;
    MusicContext music_;   // the key of the block (readParams()): Root, Scale, Tuning and its centre
    float harmDrift_ = 0.0f, fadeStep_ = 0.0005f;
    // 1.12.2 caches: the last input of a coefficient computation and its result (see where used).
    // prepare() invalidates the ones that depend on the sample rate.
    bool uniValid_ = false;
    float uniDet_ = 0.0f;
    int uniN_ = 0;
    float hU_[3] = {1.0f, 0.0f, 0.0f};
    // Mood macros (smoothed Drone, Space, Dream, Memory).
    float macro_[4] = {0.5f, 0.5f, 0.0f, 0.0f};
    // Bases the evolution modulates.
    float wave1_ = 2, morph1_ = 0, wave2_ = 1, morph2_ = 0.4f, cents1Base_ = 0, cents2Base_ = 0;
    float cutLogBase_ = 11, noiseBase_ = 0, ensDepthBase_ = 0.5f, bloomBase_ = 0.5f, shimBase_ = 0.15f;
    float pan1_ = 0, pan2_ = 0, lvl1_ = 0.75f, lvl2_ = 0.5f;

    // Evolution engine.
    uint64_t clock_ = 0, blockClock_ = 0;      // absolute sample clock (grid for all control work)
    uint32_t curHash_ = 0;   // the sound's hash this block (CAPTURE keeps it, the status compares)
    uint32_t hashNorm_[kNumParams] = {}, hashVal_ = 0;   // 1.20.1: soundHashCached() inputs / result
    int hashNotes_[kMaxHeld] = {}, hashNoteN_ = -1;
    bool hashValid_ = false;
    double blockPpq_ = 0.0, ppqPerSample_ = 0.0, beatsPerBar_ = 4.0;
    float depth_ = 0, stab_ = 0.75f, movement_ = 0.4f;
    bool lastCapBtn_ = false, lastRecBtn_ = false, lastReEvoBtn_ = false;
    FxMod fxMod_, fxRing_[kRing];

    // The layers: bus generators (Water, Cosmos, Sky, City, Black Hole) and inserts (Colour, Grain,
    // Strings). Their targets are set by the control code through layers_.water() etc.
    LayerEngine layers_;
    Colour::Tick colRing_[kRing];                       // pitch classes / vowel motion per FX tick
    float vowelMove_ = 0.0f;
    // Grain defaults (Mix, Size ms, Dens /s, Pitch, Spray, Spread, Reverse, Freeze).
    static constexpr float kGrainDef[kNumGrain] = {0.0f, 120.0f, 12.0f, 0.0f, 20.0f, 60.0f, 0.0f, 0.0f};
    // 1.19 (Phase 26): mod-matrix / Express values of the Grain and Strings destinations, one
    // entry per FX tick (like colRing_); the stages read them when they latch on the 128 grid.
    GrainCloud::Mod grainRing_[kRing];
    SympStrings::Mod strRing_[kRing];
    void stageModSnapshot();
    // Strings defaults (Mix %, Decay s, Bright %, Spread %, Range, Detune %).
    static constexpr float kStrDef[kNumStr] = {0.0f, 8.0f, 50.0f, 70.0f, 1.0f, 15.0f};
    TextureBank texBank_;                                  // 1.20 Texture files (constructor / prepare)
    // Texture defaults (Mix %, slot, Pitch, Scan %, Pos %, Grain ms, Tone %, Width %).
    static constexpr float kTexDef[kNumTex] = {0.0f, 0.0f, 1.0f, 20.0f, 0.0f, 300.0f, 50.0f, 60.0f};
    // 1.27 Strum (chunk rate, audio thread): Amt and its glide, step clock in steps, settings.
    // 1.61 rhythm (NebulaRhythm.h; audio thread). rhy_ = the grid settings (the step gate / Duck on the bus is the
    // EffectsEngine's, which copies them every block); rhyFree_ = the grid's position (quarter notes) while the MPC is stopped; rhyQ0_ = the
    // position at this block's first sample. rhythmTick() (per chunk, only while an Euclid layer or the
    // Steps source runs): the swung step under the chunk, a new step "fires" (after its Human delay).
    Rhythm rhy_;
    double rhyFree_ = 0.0, rhyQ0_ = 0.0;
    float rhyBeats_ = 0.25f;
    int eucStars_ = 0, eucDrops_ = 0, eucSparks_ = 0, eucRot_ = 0;
    bool rhyTickOn_ = false;           // an Euclid layer or the Steps source needs rhythmTick()
    int64_t rhyK_ = 0, rhyFiredK_ = INT64_MIN;
    bool rhyFire_ = false;             // this chunk: step rhyK_ fires (Euclid layers test their pattern)
    float rhyFireLvl_ = 1.0f;          // its level (Human)
    bool seqOn_ = false;               // a mod slot uses the Steps source
    float seqVal_ = 0.0f, seqGlide_ = 0.2f;
    int64_t seqK_ = INT64_MIN;
    float seqT_ = 0.0f;
    void rhythmTick();
    // 1.62 Cosmos (NebulaCosmos.h; audio thread). cosTick() once per chunk after waterTick(), only while
    // COSMOS is on or the stage still sounds; cosHz_ = Hz of the key's notes (0 = not in the key), rebuilt
    // when the key changes (cosSig_), cosGen_ counts the rebuilds.
    float cosHz_[128] = {};
    uint64_t cosSig_ = ~0ull;
    int cosGen_ = 0;
    int eucPulsar_ = 0;
    void cosTick();
    bool keyTable();               // 1.64: rebuilds cosHz_ when the key changes (Cosmos, Endless, Satellite); true if it did
    bool keyDrone_ = false;        // 1.64: keyTable(): a note sounds (gate or Hold)
    // 1.67 City (NebulaCity.h; audio thread). cityTick() once per chunk after skyTick(), only while CITY is on or
    // the stage still sounds; it shares the key table (keyTable()) and the root.
    void cityTick();
    // 1.64 Endless + Satellite (NebulaSky.h; audio thread). skyTick() once per chunk after cosTick(), only
    // while one of them is on or still sounds.
    void skyTick();
    // 1.61 Strum upgrades (Arp Pattern, Ratchet, Arp Chance, Accent, Human); at their defaults the
    // 1.60 strum runs unchanged.
    // Rhythm defaults (Step Gate 0, 1/16, 16 steps, Soft, Swing 50, Chance 100, Human 0, Seq Glide 20,
    // Euclid Off x3, Rotate 0, Duck 0, 1/4, Soft, Arp As Mode, Ratchet 0, Arp Chance 100, Accent 0,
    // Step 1..16 levels: an accented two-bar groove).
    static constexpr float kRhyDef[] = {0.0f, 4.0f, 16.0f, 0.0f, 50.0f, 100.0f, 0.0f, 20.0f,
                                        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                                        0.0f, 0.0f, 100.0f, 0.0f,
                                        100.0f, 0.0f, 60.0f, 0.0f, 100.0f, 0.0f, 60.0f, 30.0f,
                                        100.0f, 0.0f, 60.0f, 0.0f, 100.0f, 40.0f, 80.0f, 20.0f};
    static_assert(sizeof(kRhyDef) / sizeof(kRhyDef[0]) == (size_t)kNumRhy, "one default per rhythm parameter");
    // 1.62 Cosmos defaults (COSMOS Off, Level 70, Key 80, Width 70, Whistlers 40, Whistle Fall 2 s, Mag Chorus 30,
    // Chorus Rise 50, Pulsar 0, Pulsar Rate CP 1919, Euc Pulsar Off, Pulsar Tone 50, Hiss 25, Static 0, Tone 50).
    // the program tail holds: kRhyDef, then these.
    static constexpr float kCosDef[] = {0.0f, 70.0f, 80.0f, 70.0f, 40.0f, 2.0f, 30.0f, 50.0f,
                                        0.0f, 2.0f, 0.0f, 50.0f, 25.0f, 0.0f, 50.0f};
    static_assert(sizeof(kCosDef) / sizeof(kCosDef[0]) == (size_t)kNumCos, "one default per Cosmos parameter");
    // 1.64 extras defaults (Tide 10 min, Free; Endless 0, Rise, 20 s per octave, Glide; Satellite 0, 6 s, 40 %, 2 Oct).
    // 1.65 brass voice defaults (Sub Shape Sine; Flt Env Amt 0, Atk 300 ms, Fall 1.5 s, Sus 60 %, Bite 0; Vel Bright 0,
    // Key Track 0; VLFO Delay 0 s): appended to the same table (the tail goes on after the 1.64 extras).
    // 1.66 effects defaults (Dly Mode Stereo, Dly Sat 0, Ens Mode Normal): appended too.
    // 1.67 City defaults (CITY Off, Level 70, Scene Traffic, Tone 50, Event Rate 30, Event Mix 50, Distance 40,
    // Width 70): appended too (Mute City, live, is not in the tail).
    static constexpr float kX3Def[] = {10.0f, 0.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f, 6.0f, 40.0f, 1.0f,
                                       0.0f, 0.0f, 300.0f, 1500.0f, 60.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                       0.0f, 0.0f, 0.0f,
                                       0.0f, 70.0f, 0.0f, 50.0f, 30.0f, 50.0f, 40.0f, 70.0f};
    static_assert(sizeof(kX3Def) / sizeof(kX3Def[0]) == (size_t)kNumX3, "one default per 1.64 extra / 1.65 / 1.66 / 1.67 parameter");
    static constexpr float x4Def(int i) { return kX3Def[i - kX3First]; }   // 1.65: default of a brass-voice parameter (1.66: + effects)
    static float tailDef(int k) { return k < kNumRhy ? kRhyDef[k] : k < kNumRhy + kNumCos ? kCosDef[k - kNumRhy] : kX3Def[k - kNumRhy - kNumCos]; }
    // Late defaults (the programs are built before these parameters exist): Mono Bass Off, 120 Hz;
    // Pulse 0 %, 1/8, Sine, 50 %; Strum 0 %, Up, 1/4, 200 %; 1.31 filter LP, Flt2 Off, +1 oct, 0 %,
    // Series, Flt FM 0 %.
    static constexpr float kLateDef[] = {0.0f, 120.0f, 0.0f, 7.0f, 0.0f, 50.0f, 0.0f, 0.0f, 10.0f, 200.0f,
                                         0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                         0.0f, 0.0f,    // 1.32 Shim Blend 0 %, Shim Mode Normal
                                         1.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f,    // 1.33 1/3 off, 1/4 off, 1:1, 1:1
                                         0.0f, 0.0f, 60.0f,    // 1.34 Cross FM 0 %, Pairs, Tone 60 %
                                         2000.0f, 100.0f, 0.0f, 0.0f,   // 1.35 Decay 2 s, Sustain 100 %, curves 0
                                         0.0f,     // 1.36 Water Sync Off
                                         0.2f, 0.2f, 300.0f, 50.0f, 0.8f, 0.0f,    // 1.37 sources
                                         0.0f, 0.0f, 0.0f, 0.0f,                   // 1.38 Macro 1-4 at 0
                                         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,       // 1.38 macro routes Off / 0 %
                                         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                         0.0f, 1.0f, 1500.0f,    // 1.39 Chord Prog Off, 2 bars, 1.5 s
                                         0.0f, 0.0f, 2.0f, 100.0f, 0.0f, 70.0f, 0.0f,    // 1.40 looper
                                         0.0f, 70.0f,    // 1.41 Binaural Off, 3D Depth 70 %
                                         0.0f,           // 1.42 Prog Mode Parallel
                                         0.0f,           // 1.49 CPU Guard Off
                                         0.0f, 0.0f, -12.0f, 20.0f,    // 1.53 Horizon 0 %, COLLAPSE, Redshift -12 st, Fall Time 20 s
                                         0.0f, 0.0f,                   // 1.57 XY X / XY Y at rest (0 %: no route moves)
                                         50.0f};                       // 1.59 Sparks 50 % (sparse)
    static_assert(sizeof(kLateDef) / sizeof(kLateDef[0]) == (size_t)kNumLate, "one default per late parameter");
    // Water defaults (WATER, Level %, Scene, Depth %, Drop Source, Density %, Notes, Scene Amt %,
    // Bed, Bed Level %, Waves %, Wave Period s, Abyss %, Sonar %, Submerge %, Width %).
    static constexpr float kWaterDef[kNumWater] = {0.0f, 70.0f, 0.0f, 0.0f, 1.0f, 35.0f, 1.0f, 50.0f,
                                                   1.0f, 40.0f, 0.0f, 9.0f, 0.0f, 0.0f, 0.0f, 70.0f};
    std::atomic<int> texMissing_{-1};                      // slot whose project file is missing (-1 none)
    std::string texMissingName_;                           // its name (UI thread: kept in the state)
    float texKeyHz(const Voice& v) const
    {
        float c = vox_.synth().wow() + vox_.bend() + v.tune + mod_.frame().cents + vox_.prog().cents() + v.dia;
        if (bhCents_ != 0.0f) c += bhCents_;   // 1.53 redshift
        if (v.gl != 0.0f) c += v.gl;           // 1.74 BED
        return v.baseHz * std::exp2(c / 1200.0f);
    }
    int texSlotOf(const char* file) const { const int i = texBank_.find(file); return i < 0 ? 0 : i; }
    std::atomic<int> writeRun_{-1};
    std::atomic<bool> lastMutBtn_{false}, lastBackBtn_{false}, lastFwdBtn_{false};   // MUTATE / MUT BACK / MUT FWD as last written
    int quality_ = kQNormal;
    EffectsEngine effects_;   // the bus effects (NebulaEffects.h)

    // Staged state (UI -> audio thread); the held-note snapshot (audio -> UI thread) is the VoiceEngine's.
    std::atomic<uint32_t> stagedSeq_{0};
    std::atomic<bool> loadingState_{false};
    uint32_t adoptedSeq_ = 0;
    // 1.13.1: extra state loaded but not yet adopted by the audio thread (reset()): a save in
    // between returns these bytes, not the stale published snapshot. UI / host thread only.
    std::vector<uint8_t> loadedExtra_;
    std::atomic<bool> loadedPending_{false};
    int stagedNotes_[kMaxHeld] = {}, stagedVels_[kMaxHeld] = {}, stagedCount_ = 0;
    // Evolution snapshot (seqlock) and status for the value texts; staged evolution state.
    std::atomic<uint32_t> pubSeq_{0};
    std::atomic<uint32_t> pub_[kPubWords] = {};
    std::atomic<int> statusSnap_{0};
    std::atomic<uint32_t> genSnap_{0};
    EvoState stagedEvo_, stagedCap_;
    uint32_t stagedCapHash_ = 0;
    bool stagedHasEvo_ = false, stagedCapValid_ = false;
    uint32_t stagedSchema_ = StateCodec::kSchemaVersion;   // the schema of the loaded project (adoptEvoState())

    // The movement (ModulationEngine, NebulaModulation.h): the mod matrix, sources, Express, macros, POWER, Flyby,
    // into a ModFrame per control tick (mod_.frame()). The modulator phases / sources of a loaded project wait here
    // (staged*) until reset() adopts them; a capture with sources = one made since 1.44 (a 1.37-1.43 project's
    // capture has none: RECALL leaves the sources running, as it did then).
    ModulationEngine mod_;
    ModState stagedMod_, stagedModCap_;
    SrcState stagedSrc_, stagedSrcCap_;
    bool stagedHasSrc_ = false, stagedSrcCapValid_ = false, stagedHasMod_ = false;
    // What the engine asks of Nebula during a tick (see NebulaModulation.h).
    struct ModPort
    {
        Nebula& n;
        float pressure() const { return n.pressureTarget(); }
        float flySpeed() const { return n.pv(kFlySpeed); }
        float flyDist() const { return n.pv(kFlyDist); }
        int flyDir() const { return n.getInt(kFlyDir); }
        void bedMod(float* raw) const { if (n.under_) n.bedMod(raw); }
    };
    // LFO Div (the table: ModulationEngine::kLfoDivBeats).
    static constexpr int kLfoDivs = ModulationEngine::kLfoDivs, kLfoDivDef = 10;   // default 1/1 (one 4/4 bar)
    // Orbit Div table: bars of the MPC time signature.
    static constexpr int kOrbDivs = Evolution::kOrbDivs, kOrbDivDef = 3;     // default 4 bars (bars: Evolution)
    bool macroSettledPrev_ = false;   // 1.50.3: the mood macros settled (the mix rule: FxControls::mixLegacy)
    bool lastFlyBtn_ = false;   // FLYBY: every press (a change of the switch) starts a pass

    // Constellation (Phase 6): step clock (live, captured, staged), voices, settings.
    StarState star_, starCap_;
    double stagedStar_ = 0.0, stagedStarCap_ = 0.0;
    // 1.36 Water clock (32-sample ticks): k = clock_ / 32 + waterOff_ (free) or the song position
    // (Water Sync on, transport playing); CAPTURE stores it, RECALL rewinds the water to it.
    int64_t waterOff_ = 0, waterK_ = 0, waterCap_ = 0, waterLoadK_ = 0;
    bool waterLoadPending_ = false;
    double stagedWater_ = 0.0, stagedWaterCap_ = 0.0;
    bool stagedHasWater_ = false;
    // The step clock of Strum / Arp and the chord progression at this control tick.
    VoiceClock voiceClock() const { return {starSong_, ppqPerSample_, blockPpq_, beatsPerBar_, clock_, blockClock_}; }
    // CPU Guard (runtime only, never saved; NebulaCpuGuard.h). Level 0 = no cap; readParams() applies the level.
    static constexpr int kGuardMax = CpuGuard::kMax;
    static constexpr int kGuardUni[kGuardMax + 1] = {kMaxUni, 5, 3, 2, 1};
    static constexpr int kGuardVox[kGuardMax + 1] = {kMaxVoices, kMaxVoices, kMaxVoices, 6, 4};
    CpuGuard guard_;
    // Would this level cap anything? Unison and Voices read live after the block (its events may have
    // written them); the second engine is thinned too while it plays or is being edited.
    bool guardBites(int level) const
    {
        int uni = clamp(getInt(kUnison), 1, kMaxUni);
        if (quality_ == kQEco && uni > kEcoUni) uni = kEcoUni;
        const int vox = clamp(getInt(kVoices), 2, kMaxVoices);
        if (!inner_ && two_ != nullptr && (bedSt_.load(std::memory_order_relaxed) == 2 || view_.load(std::memory_order_relaxed) != 0) && two_->guardBites(level)) return true;
        return kGuardUni[level] < uni || kGuardVox[level] < vox;
    }
    struct GuardPort
    {
        const Nebula& n;
        bool bites(int level) const { return n.guardBites(level); }
    };
    int progPc(int pitch) const { return vox_.prog().pc(pitch, music_); }   // a pitch where the progression puts it
    // 1.40 looper (NebulaLoop.h): state for the Loop status text, edge detection of the buttons.
    Looper looper_;   // 1.74: built in the constructor's list (its worker also makes the BED)
    bool lastLoopBtn_ = false, loopNoAuto_ = false, loopPressPending_ = false;   // 1.51.1: press waiting for the buffer
    std::atomic<int> loopStateSnap_{0};
    std::atomic<bool> loadShown_{false};   // 1.52.1: the Loop text was read as "Loading" (formatValue, UI thread)
    // 1.41 binaural space (binTick() per chunk after modTick; the render ramps across the chunk).
    bool binOn_ = false;
    float binDepth_ = 0.7f;
    nebula::Binaural bin_;             // ear delays / head shadow (NebulaBinaural.h, shared with Nebula FX)
    void binTick();
    int waterSync_ = 0;
    double waterDivBeats_ = 1.0, waterBpm_ = 120.0;
    // 1.36 mod-matrix / Express routes to the Colour, Texture, Water, Pulse and Strum destinations.
    bool extMod_ = false, pulseExt_ = false;
    float extBase_[7] = {};
    float pulseRing_[kRing] = {};   // 1.36 Pulse route per 32-sample chunk (kRing chunks = 1024 samples >= a block)
    void applyExtMod();
    bool stagedHasStar_ = false;

    // Poly ratios: PolyRatios (NebulaTypes.h).
    // 1.55 routes to the Cross FM / subharmonic / envelope / filter / shimmer destinations (Move::kXfm ..
    // kShimMd): the values readParams() read (bases) and the step offsets of the stepped ones (hysteresis).
    struct Base155
    {
        float xfm = 0, xfmTone = 0, sub1 = 0, sub2 = 0, sus = 1, ac = 0, rc = 0, f2oct = 0, fm = 0, bl = 0;
        int div1 = 3, div2 = 4, m1 = 0, m2 = 0, route = 0, shMode = 0;
    };
    bool ext155_ = false;
    Base155 b155_;
    int subStep_ = 0, f1Step_ = 0, f2Step_ = 0, shStep_ = 0;
    void apply155();
    // 1.68 routes to Amp Atk / Amp Rel / FEnv Atk / Drive / City Lvl / Evt Rate / Distance (Move::kAmpAtk ..
    // kCityDistD): the values readParams() read (bases).
    struct Base168
    {
        float atk = 2500, rel = 6000, fatk = 10, drive = 0, city = 0, rate = 0, dist = 0;
    };
    bool ext168_ = false;
    Base168 b168_;
    void apply168();
    // 1.69 routes to the Cosmos (Move::kCosLvlD .. kCosToneD): the values readParams() read (bases).
    struct Base169
    {
        float lvl = 0, whis = 0, chorus = 0, pulsar = 0, hiss = 0, stat = 0, tone = 0.5f;
    };
    bool ext169_ = false;
    Base169 b169_;
    void apply169();
    // 1.14 Program Morph: program names / values (constructor) and the morph engine (audio thread).
    ProgramBank progs_;   // the factory programs (NebulaProgramBank.h): names, values, the pre-1.48 numbers
    ProgramMorph morph_;
    mpc::MidiEvent subMidi_[kMaxMidiEvents];   // MIDI of one piece of a block (process())
    // A continuous parameter as the engine uses it: the knob value (A) while Morph is 0 (get()
    // itself: bit-exact 1.13.3), else morphed towards the target program (B).
    float pv(int i) const { return morph_.active() ? morph_.value(*this, i) : getA(i); }
    // 1.20.1 (Phase 29, CPU): get() with the last plain value remembered per parameter (same
    // normalised bits -> same toPlain() result; saves a pow() per log parameter per block). Audio
    // thread (and prepare / reset while the audio is stopped) only: readParams() via pv().
    float getA(int i) const
    {
        const float v = getNormalised(i);
        uint32_t b; std::memcpy(&b, &v, 4);
        PlainMemo& m = memo_[i];
        if (b != m.bits) { m.bits = b; m.plain = param(i).toPlain(v); }
        return m.plain;
    }
    struct PlainMemo { uint32_t bits = 0xFFFFFFFFu; float plain = 0.0f; };   // NaN bits: never a value
    mutable PlainMemo memo_[kNumParams];
    int prsCurve_ = 1;   // Press Curve (pressureTarget())
    Stars::Voice stars_[Stars::kPool];
    int64_t starLast_ = 0;
    int starSrc_ = 0;   // step clock source: 0 free, 1 song position, 2 Orbit
    bool starOn_ = false, starSync_ = true, starSong_ = false, starChord_ = false, starsActive_ = false;
    float starLvlT_ = 0.0f, starLvl_ = 0.0f, starA0_ = 0.0f, starA1_ = 0.0f;
    float starDens_ = 0.35f, starLen_ = 3.0f, starTone_ = 0.35f, starWidth_ = 0.6f, starKill_ = 0.99f;
    double starBeats_ = 2.0, starSec_ = 1.0;
    int starRange_ = 2, starOct_ = 0;

    // 1.53 Black Hole (NebulaControls.h bhTick / bhApply, layers in NebulaBlackHole.h).
    enum BhState { kBhIdle = 0, kBhFall, kBhInside, kBhBounce };
    void bhTick(bool advance);   // control grid, right after modTick()
    void bhApply();              // the effect on the values readParams() read (from bhBase_)
    void bhSpark(int64_t k, float vel, float lv);
    struct BhBase
    {
        float det = 0.0f, spr = 0.0f, lfoInc = 0.0f, cutLog = 0.0f, air = 0.0f, revDamp = 0.0f, revMix = 0.0f;
        float dly = 0.0f, grainSpread = 0.0f, grainSpray = 0.0f;
        double starSec = 1.0;
        ModulationEngine::Rates mod;   // the evolution clock, the LFO, Gravity and Vox LFO rates
        bool spec = false;
    } bhBase_;
    float bhKnob_ = 0.0f, bhRed_ = -12.0f, bhFall_ = 20.0f;   // Horizon 0..1, Redshift st, Fall Time s (per block)
    float bhSparks_ = 0.5f;          // 1.59 Sparks 0..1 (per block)
    float bhH_ = 0.0f;               // effective horizon 0..1 (knob + mod + collapse, glided ~0.1 s)
    float bhC_ = 0.0f, bhC0_ = 0.0f; // collapse amount 0..1 and its value when the fall / bounce began
    float bhP_ = 0.0f;               // fall / bounce progress 0..1
    float bhCents_ = 0.0f;           // redshift in cents (glided ~0.3 s), added to every pitch
    float bhTf_ = 1.0f;              // time factor (1 = normal time) for wow / flutter
    float bhCoef_ = 0.3f, bhCentsCoef_ = 0.1f, driftCoef0_ = 0.001f;
    int bhState_ = kBhIdle;
    bool bhOn_ = false;              // the effect is applied (else every value is readParams()'s own)
    bool bhSpec_ = false;            // event horizon: Spectral Freeze held (hysteresis 0.85 / 0.9)
    bool lastColBtn_ = false, bhPress_ = false;
    std::atomic<int> bhStateSnap_{-1}; // for the COLLAPSE value text (UI thread); -1 = never pressed


    // ---- live performance (LiveEngine, NebulaLive.h): scenes, Journey, set list, SOUNDS page, Quantize, mutes,
    // Swell In, FADE OUT, Safety, Pad Notes, CC Map ----
    // A parameter write that is not a press, not a run, no parameterChanged() (any thread).
    void quiet(int i, float plain) { values_[(size_t)i]->store(param(i).toNormalised(plain), std::memory_order_relaxed); }
    // The LiveEngine reads and writes the parameters live, and asks for what belongs to the rest of Nebula, through
    // this port (see NebulaLive.h).
    struct LivePort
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
        void collapse() { n.bhPress_ = true; }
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
    LiveEngine live_;
    static LiveEngine::Transport liveTransport(const mpc::ProcessContext& ctx)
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
    // Start of every block / piece (before readParams): glides write their values, bar-quantized actions fire;
    // then the MPC's redraw: at most every 0.1 s on a change (a scene reached, a mute, a pad), every second while
    // gliding (with DUO, duoDisplay() does it).
    void liveTick(const mpc::ProcessContext& ctx)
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
    void outTick() { LivePort p{*this}; live_.outTick(p); }   // either engine (DUO: duoPiece())
    bool liveMoving() { LivePort p{*this}; return live_.moving(p); }
    bool liveWaits() { LivePort p{*this}; return live_.waits(p); }
    int64_t liveBarIn(const mpc::ProcessContext& ctx) { LivePort p{*this}; return live_.barIn(p, liveTransport(ctx)); }
    void liveReset(bool fresh) { LivePort p{*this}; live_.reset(p, fresh); }
    void liveEdited(int index) { LivePort p{*this}; live_.edited(p, index); }
    bool livePad(const mpc::MidiEvent& ev) { LivePort p{*this}; return live_.pad(p, ev.isNoteOn(), ev.isNoteOff(), ev.note()); }
    bool liveCc(const mpc::MidiEvent& ev) { LivePort p{*this}; return live_.cc(p, ev.isController(), ev.controller(), ev.controllerValue()); }
    float swellMs(bool newPhrase) { LivePort p{*this}; return live_.swellMs(p, newPhrase); }
    void liveOutEnd() { LivePort p{*this}; live_.outEnd(p); }
    void progGo(int pr, uint64_t start) { LivePort p{*this}; live_.progGo(p, pr, start); }   // the set list's, SOUNDS page's, DUO's
    void soundView(int type) { LivePort p{*this}; live_.soundView(p, type); }   // the page shows this type
    void soundSync(int pr) { LivePort p{*this}; live_.soundSync(p, pr); }       // the page goes to program pr
    void liveParamChanged(int index, float plain, bool inRun);   // after the class: the live, DUO and example parameters
    bool liveText(int index, float plain, std::string& out);     // after the class
    bool duoText(int index, float plain, std::string& out);
    uint64_t dispNext_ = 0, dispTick_ = 0;
    std::atomic<bool> dispReq_{false};   // ask the MPC to redraw (any part, any thread)
    int evPos_ = 0;                      // where in the block the event being handled is (Swell In)
    int padBaseNow() const   // the first note of Pad Notes (-1 = Off)
    {
        static const int kPadBase[6] = {-1, 0, 12, 24, 36, 48};
        return kPadBase[clamp(getInt(kPadNotes), 0, 5)];
    }

    // ---- 1.74 / 1.77 DUO (NebulaDuo.h) ----
    static constexpr int kRoles = 6;                 // bass, three of the triad, colour, top
    static constexpr int kDuoKey[4] = {kRoot, kScale, kTuning, kPlanet};
    static uint16_t duoScale(int scale);
    static void duoChordPcs(uint16_t mask, int c, int* o);
    std::string chordName(int c) const;
    int sndShown() const { return live_.soundShown(); }

    // The outer instance: it owns the second engine and everything the two share. Which engine is the SOLO changes with
    // SET AS BED; nobody else may assume that the outer instance is the one being played.
    enum Job { kJobResume = 0, kJobClone };
    enum View { kSoloTwo = 1, kEditBed = 2 };        // view_
    enum Msg { kMsgNone = 0, kMsgHold, kMsgIsBed, kMsgDone, kMsgBusy, kMsgNoRam };
    struct Note { uint8_t note = 0, vel = 0; };
    struct Over { int i; float n; };                 // a normalised value that wins over the one in a chunk
    static constexpr int kQueue = 32;
    const bool inner_;                               // made by top_
    Nebula* const top_;                              // the outer instance (itself, if it is the one)
    Nebula* two_ = nullptr;
    std::atomic<int> view_{0};
    Nebula& engine(bool bed) { return bed != ((view_.load(std::memory_order_acquire) & kSoloTwo) != 0) ? *two_ : *this; }
    Nebula& soloE() { return engine(false); }
    Nebula& bedE() { return engine(true); }
    Nebula& shown(int i);
    bool duoRuns() const
    {
        return !inner_ && (bedSt_.load(std::memory_order_relaxed) != 0 || view_.load(std::memory_order_relaxed) != 0 || getBool(kDuo)
                           || setReq_.load(std::memory_order_relaxed) || setSt_.load(std::memory_order_relaxed) != 0 || msgLeft_ > 0);
    }
    // Host calls (NebulaDuo.h).
    static VstIntPtr hostCall(AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr value, void* ptr, float opt);
    static void hostSet(AEffect* e, VstInt32 index, float value);
    static float hostGet(AEffect* e, VstInt32 index);
    VstIntPtr hostSave(void** out);
    bool hostLoad(const uint8_t* data, size_t size);
    static bool chunkScan(const uint8_t* data, size_t size, size_t& end, std::vector<std::pair<std::string, size_t>>& at);
    void chunkLoad(Nebula& e, const uint8_t* data, size_t size, const std::vector<Over>& over);
    void overGlobals(std::vector<Over>& o) const;
    void stashLoad(Nebula& e);
    static int fromChords(int lead) { return lead == 3 ? 2 : lead + 1; }   // DUO Chords -> Chords By (Follow: the chord stays, on Pads)
    std::vector<uint8_t> chunkOut_, stash_;          // stash_: the BED of a project that DUO has not used yet (bedM_)
    Note stashNt_[kMaxVoices];
    int stashN_ = 0;
    std::atomic<bool> played_{false};
    uint8_t globalAt_[kNumParams] = {};
    // Making engines (bedM_ held, never the audio thread).
    bool bedMake(int job);
    void engineFresh(Nebula& e);
    static void bedJob(void* self);
    void duoPrepare();
    std::mutex bedM_;
    std::atomic<int> bedSt_{0};                      // 0 off, 1 asked for, 2 ready (the audio thread's), 3 no memory
    std::atomic<int> job_{kJobResume};
    std::atomic<const Nebula*> making_{nullptr};
    double bedRate_ = 0.0;
    bool bedHas_ = false;                            // the resting BED has a sound of its own (bedM_)
    uint8_t bedLoad_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};    // a loaded project's voicing (bedM_)
    // Audio thread.
    void duoPiece(mpc::ProcessContext& ctx);
    void duoMidi(mpc::ProcessContext& ctx, Nebula& s, Nebula* b, bool want);
    bool duoTakes(const mpc::MidiEvent& ev, Nebula& s, bool ready);
    void duoOut(float* L, float* R, int n, bool mix);
    void duoDisplay(int n);
    void duoMode(Nebula& b, bool fresh);
    void duoSend(int chord, int vel, int at);
    int duoDegree(int note);
    int duoLead(const mpc::ProcessContext& ctx, int chord, bool tap, bool fresh);
    void setTick(Nebula& s);
    void setSwap();
    void newChordEnd();
    void say(int msg);
    bool editTo(bool bed);
    void viewShow();
    void pairInit();
    void pairGo(int p, uint64_t start);
    void pairCheck();
    nebduo::AutoWalk duoAuto_;
    int leadMode_ = 0, leadVel_ = 90;
    bool leadTap_ = false;
    std::atomic<int> pairReq_{0};
    int pairSolo_[nebduo::kNumPairs] = {}, pairBed_[nebduo::kNumPairs] = {};   // program numbers
    std::atomic<bool> setReq_{false}, pairNow_{false};   // pairNow_: the BED changes with the pair, no second wait
    std::atomic<int> setSt_{0}, setProg_{-1}, msg_{0};   // SET AS BED: 0 idle, 1 the old BED fades, 2 the new SOLO is being made, 3 called off by a load, 4 the two change places
    int msgLeft_ = 0;
    float setG_ = 1.0f;
    mpc::MidiEvent queue_[kQueue];                   // keys pressed meanwhile: the new SOLO's
    int queueN_ = 0, ncKeys_ = 0;
    bool ncDown_[128] = {};                          // NEW CHORD: the keys that play it
    uint64_t shellClk_ = 0, shellDisp_ = 0, shellTick_ = 0;
    std::atomic<int> editGuard_{0};                  // samples left in which a late knob value of the other sound is dropped
    std::atomic<int> bedProgCur_{0};
    int bedGen_ = 0, duoGen_ = 0;
    int duoChord_ = 0, duoLast_ = 1, duoShown_ = 0;
    bool duoRun_ = false, duoFd_ = false;
    float duoG_ = 0.0f, duoG0_ = 0.0f, duoG1_ = 0.0f, room_ = 0.0f, roomAtk_ = 0.02f, roomRel_ = 0.002f;
    float duoBuf_[2][kFxTick] = {};
    mpc::MidiEvent bedMidi_[kMaxMidiEvents];
    int bedMidiN_ = 0;
    std::atomic<bool> duoWait_{false};               // BED Sound waits for the bar line (text)
    std::atomic<uint32_t> duoPub_[2] = {{0xFFFFFFFFu}, {0xFFFFFFFFu}};   // the notes of the roles (project)

    // 1.76 modulation examples (NebulaExample.h).
    static constexpr int kExSlots = 6, kExNoRoom = 7, kExVals = 7, kExKeepReq = 100;
    static_assert(kExSlots == ModulationEngine::kExSlots, "the example slots of the snapshot and the engine");
    std::atomic<int> exReq_{-1}, exSlot_{0}, exLfo_{0}, exOn_{0};
    std::atomic<float> exBak_[kExVals] = {};
    std::atomic<bool> exGlide_{false};
    static void exParams(int slot, int lfo, int* p);
    void exDrop();
    void exOff();
    void exGo(int e);
    void exTick();
    void exChanged(int index, float plain);
    void exReset();
    void exSave(std::vector<uint8_t>& out) const;
    void exLoad(const uint8_t* d, size_t size);

    // Either engine.
    void duoKeepKey();
    bool duoKey_ = false, duoKeyOk_ = false;         // DUO is on: programs leave the key alone
    float duoKeyN_[4] = {};
    bool bare_ = false, engOnly_ = false;            // no output stage / a reset that leaves the shared output stage alone
    std::atomic<bool> keepG_{false};                 // a preset for this engine only: the shared values stay
    std::atomic<bool> adopting_{false};
    uint8_t loadVoicing_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const TextureBank* texShare_ = nullptr;
    // This engine is the BED (under_). As Played: an ordinary Nebula that holds its chord (chord_); else isBed_: six
    // voices play the chords of the key.
    bool under_ = false, isBed_ = false;
    void bedRole(bool bed);
    bool chordTake();
    void chordStart();
    void chordStop(bool fade);
    void chordPut(int note, int vel);
    void chordPublish();
    void bedHold();
    float seamSec() const { return under_ && bedSounds() ? std::max(2.0f, get(kSeamless)) : get(kSeamless); }
    Note chord_[kMaxVoices];
    int chordN_ = 0;
    std::atomic<uint32_t> chordPub_[5] = {};         // count, then note | vel << 8, two a word
    std::atomic<bool> chordNew_{false};              // a project's chord waits in chordIn_
    std::atomic<uint32_t> chordIn_[5] = {};
    void bedEvent(const mpc::MidiEvent& ev);
    void bedTick();
    void bedVoices(bool hit);
    void bedSet(int r, int note, bool hit);
    void bedGlide(Voice& v);
    void bedMod(float* raw) const;
    float bedOscSnap(int note, int semi) const;
    bool bedSounds() const;
    int role_[kRoles] = {-1, -1, -1, -1, -1, -1};    // the voice of each role (-1 = silent)
    uint8_t bedSaved_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};   // a project's voicing for the first chord
    int bedChord_ = 0, bedUp_ = 0, bedAlloc_ = -1;
    uint16_t bedMask_ = 0, bkMask_ = 0x05AD;         // the chord / the scale, above the key's root
    int bkRoot_ = 0, bkTuning_ = 0, bkPlanet_ = 0, bkOct_ = 0;
    bool bkPedal_ = true;
    float bkGlide_ = 1500.0f, drama_ = 0.5f, dramaT_ = 0.5f, bloom_ = 0.0f, bloomT_ = 0.0f, roomDark_ = 0.0f;
    uint32_t bedSig_ = 0;
};

// Member function definitions, by responsibility (Phase 12 split; pure move, 1.12.4).
#include "NebulaExample.h"      // 1.76 modulation examples
#define NEBULA_PARAM_DEFS
#include "NebulaParams.h"       // parameter definitions, the snapshot fill
#include "NebulaSetup.h"        // constructor
#include "NebulaState.h"        // extra state save / load, parameterChanged, formatValue
#include "NebulaControls.h"     // readParams, mood macros, unison layout
#include "NebulaControlTicks.h" // evolution, the movement tick, stars, rhythm grid, the layers' ticks, harmony
#include "NebulaVoices.h"       // Hold system, MIDI, voice allocation, synthesis, render
#include "NebulaDuo.h"          // 1.74 DUO: the second engine and its chords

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

// ---- the CAPTURE hash (audio thread) ----------------------------------------------------------------------------
// Hash of everything that shapes the sound (the parameters except the performance controls, plus the held notes):
// an equal hash at recall time = fully reproducible. It hashes the host's parameter set itself (like the state), so it
// reads the parameters directly. Captures in old projects stay Exact: a parameter added later counts only away from
// its default, and lists that grew hash their old normalisation.
inline uint32_t Nebula::soundHash() const
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < kNumParams; ++i)
    {
        if (isLive(i)) continue;   // live performance controls: never the sound (the rhythm after them is)
        if (i == kHold || i == kReleaseBtn || i == kHoldMode || i == kEvoFreeze
            || i == kCapture || i == kRecall || i == kReEvolve
            || i == kFlyBtn || i == kFlySrc || i == kFlyNote) continue;
        if (i == kLoopOn || i == kLoopRec) continue;   // performance (the take is not captured)
        if (i == kCpuGuard) continue;                  // a CPU setting, not the sound
        if (i == kCollapse) continue;                  // a performance button (its state is not captured)
        // Express routes act only on live pressure / wheel (never captured): performance.
        if (i >= kPrsDst1 && i <= kPrsCurve) continue;
        // Mutate controls do not shape the sound (their results are ordinary parameters).
        if (i >= kMutate && i < kLfo1Sync) continue;
        if (i == kMutBack || i == kMutFwd) continue;   // MUTATE history buttons
        if (i >= kLockOsc && i <= kLockMod) continue;  // MUTATE locks (settings, not sound)
        // Tempo sync: a Div counts only while its Sync is on (the rule below skips defaults).
        if (i > kLfo1Sync && i <= kOrbDiv && ((i - kLfo1Sync) & 1) && !getBool(i - 1)) continue;
        // Morph: the target counts only while Morph is above 0 (Morph itself: rule below).
        if (i == kMorphTgt && get(kMorph) == 0.0f) continue;
        // Rev Mode / Shim Interval: count only when not at default (old captures stay Exact).
        if (i >= kRevMode && get(i) == param(i).def) continue;
        // The harmony, colour and later parameters count only when used, so captures made before them stay Exact.
        if (i >= kDroneVox && i < kLfo1Shape && get(i) == param(i).def) continue;
        // From the LFO shapes on: "at default" with a tolerance, because a log parameter reset to its default (old
        // projects) does not round-trip bit-exactly through normalised.
        if (i >= kLfo1Shape && std::fabs(get(i) - param(i).def) <= 1.0e-4f * std::max(1.0f, std::fabs(param(i).def))) continue;
        float v = getNormalised(i);
        // The slot destination list grew (11 -> 18 choices and more), which moved every destination's normalised
        // value; hash the 11-choice normalisation (index / 10) so captures stay Exact.
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 1)
            v = (float)getInt(i) / (float)(Move::kLegacyDest - 1);
        // The macro destinations hash their 26-choice normalisation (index / 25), from before Horizon.
        if (i >= kMac1DstA && i <= kMacLast && ((i - kMac1DstA) & 1) == 0)
            v = (float)getInt(i) / (float)(Move::kDest152 - 1);
        // Rev Mode grew (Classic / Lush + Vast): hash the two-choice normalisation (index / 1).
        if (i == kRevMode) v = (float)getInt(i);
        // The source lists grew (8 -> 12 and more): hash the 8-choice normalisation (index / 7).
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 0)
            v = (float)getInt(i) / (float)(Move::kLegacySources - 1);
        uint32_t b; std::memcpy(&b, &v, 4);
        h = (h ^ b) * 16777619u;
    }
    int notes[kMaxHeld], c = 0;
    for (const auto& v : vox_)
        if (v.held && v.env.isActive() && c < kMaxHeld) notes[c++] = v.note;
    for (int i = 1; i < c; ++i)
        for (int j = i; j > 0 && notes[j - 1] > notes[j]; --j) std::swap(notes[j - 1], notes[j]);
    for (int i = 0; i < c; ++i) h = (h ^ (uint32_t)(notes[i] + 1)) * 16777619u;
    return h;
}

// soundHash() is a pure function of the normalised parameter values and the held notes, but costs ~180 plain-value
// conversions (pow for log parameters) per block: the last hash is reused while none of its inputs changed (same
// bits). Audio thread only (handleEvoControls()).
inline uint32_t Nebula::soundHashCached()
{
    bool same = hashValid_;
    for (int i = 0; i < kNumParams; ++i)
    {
        const float v = getNormalised(i);
        uint32_t b; std::memcpy(&b, &v, 4);
        if (b != hashNorm_[i]) { hashNorm_[i] = b; same = false; }
    }
    int notes[kMaxHeld], c = 0;
    for (const auto& v : vox_)
        if (v.held && v.env.isActive() && c < kMaxHeld) notes[c++] = v.note;
    if (c != hashNoteN_) { hashNoteN_ = c; same = false; }
    for (int i = 0; i < c; ++i) if (notes[i] != hashNotes_[i]) { hashNotes_[i] = notes[i]; same = false; }
    if (!same) { hashVal_ = soundHash(); hashValid_ = true; }
    return hashVal_;
}

// 1.77: MPC_PLUGIN_ENTRY with Nebula's own host calls on top (Nebula::create(), NebulaDuo.h).
extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)
{
    if (host != nullptr && host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f) == 0) return nullptr;
    return Nebula::create(host);
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
