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
// The architecture and its rules: ARCHITECTURE.md. How each feature works: docs/engine-notes.md. Nebula's own data
// that is not an engine's is declared before the class (NebulaControlState.h, NebulaStateStage.h, NebulaDuoState.h);
// the member functions are defined in the headers included after it (NebulaPorts.h, NebulaSetup.h, NebulaState.h,
// NebulaControls.h, NebulaControlBh.h, NebulaControlTicks.h, NebulaVoices.h, NebulaDuo.h, NebulaDuoPlay.h,
// NebulaExample.h); the engines are their own headers.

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
// The engines (each includes the DSP blocks it runs) and the types they share.
#include "NebulaTypes.h"         // ParamSnapshot, ModFrame, MusicContext, the controls, the grids
#include "NebulaParams.h"        // the parameter ids (NebulaParamIds)
#include "NebulaParamDefaults.h" // their defaults for the factory programs
#include "NebulaProgramBank.h"   // the factory programs (data: NebulaPrograms.h)
#include "NebulaStateCodec.h"    // the extra-state format, schema, migrations
#include "NebulaMutator.h"       // MUTATE, its history, the press guard
#include "NebulaLive.h"          // LiveEngine: scenes, journey, set list, quantize, mutes, swell / fade, safety, pads
#include "NebulaModulation.h"    // ModulationEngine: mod matrix, sources, Express, macros, POWER, Flyby
#include "NebulaVoiceEngine.h"   // VoiceEngine: the voices, HOLD, allocation, Express input, the synthesis
#include "NebulaLayers.h"        // LayerEngine: the bus generators and the inserts
#include "NebulaEffects.h"       // EffectsEngine: the bus effects
#include "NebulaCpuGuard.h"      // CpuGuard: the CPU Guard's timing
// What Nebula's own code uses besides: the evolution lanes, the harmony tables, Program Morph, the looper, the binaural
// space, DUO's progressions, the value texts.
#include "NebulaEvolve.h"
#include "NebulaHarmony.h"
#include "NebulaMorph.h"
#include "NebulaLoop.h"
#include "NebulaBinaural.h"
#include "NebulaDuoLead.h"
#include "NebulaText.h"
// Nebula's own state, declared before the class.
#include "NebulaControlState.h"  // the control code's state: Stars, Black Hole, rhythm, Water clock, route bases
#include "NebulaStateStage.h"    // a loaded project waiting for reset(), the snapshot published for the UI
#include "NebulaDuoState.h"      // the data of DUO and the examples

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

// The parameter ids and defaults (NebulaParamDefaults), the state exchanged with the UI thread (StateStage), and the
// data of DUO and the examples (DuoState, ExampleState) are bases: Nebula's own fields, declared in their headers.
class Nebula : public mpc::Plugin, public NebulaParamDefaults, private StateStage, private DuoState, private ExampleState
{
public:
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
        i.version = 9201;   // 1.82.1 (1*1000 + 82*100 + 1, monotonic)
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
    void prepare(double sampleRate, int maxBlockSize) override;   // NebulaSetup.h

    void reset() override;   // NebulaSetup.h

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
            if (cb != bh_.lastBtn) { bh_.lastBtn = cb; if (liveWaits()) live_.collapseLater(); else bh_.press = true; }
        }
        handleHoldControls(ctx);
        handleEvoControls();

        blockClock_ = clock_;
        rhythm_.q0 = starSong_ ? blockPpq_ : rhythm_.freePos;   // 1.61: the rhythm grid at this block's first sample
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
        if (ext180_ && revRouted_) snap_.bus.revMode = revEff_;   // 1.80: the Rev Mode a route plays (apply180())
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
            b.gridQ0 = rhythm_.q0;
            b.ppqPerSample = ppqPerSample_;
            b.songPpq = starSong_ ? blockPpq_ : -1.0;
            b.stepBeats = rhythm_.beats;
            b.grid = &rhythm_.grid;
            b.fxRing = fxRing_;
            b.pulseRing = pulseRing_;
            b.pulseRoute = pulseExt_;
            b.bare = bare_;
            effects_.process(L, R, n, fxc_, bus, b, [this](float& l, float& r) { if (live_.outRuns()) live_.outSample(l, r); });
        }
        {   // the rhythm grid runs on
            const double qps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
            rhythm_.freePos = rhythm_.q0 + (double)n * qps;
            if (rhythm_.freePos >= 1.0e9) rhythm_.freePos -= 1.0e9;
        }
        if (live_.outRuns() && !bare_) liveOutEnd();
        publishEvo();
    }

private:
    // The looper on the bus (LayerEngine::inserts() calls it between Colour and Grain): records the bus here and
    // plays the take back into it, so the loop goes through the cloud, the strings and the FX. Skipped while idle.
    void loopStage(float* L, float* R, int n);   // NebulaVoices.h

    static constexpr int kMaxVoices = VoiceEngine::kMaxVoices;
    static constexpr int kMaxUni = VoiceEngine::kMaxUni;
    static constexpr int kEcoUni = 3;          // 1.9 Quality Eco: unison cap
    enum Quality { kQEco = 0, kQNormal, kQHigh };
    static constexpr int kMaxHeld = VoiceEngine::kMaxHeld;
    static constexpr int kChunk = NebulaGrid::kChunk;     // control-rate interval in samples (absolute grid)
    static constexpr int kFxTick = NebulaGrid::kFxTick;   // unison layout + FX update interval (absolute grid)
    static constexpr int kRing = NebulaGrid::kRing;       // FX ticks remembered within a block (4096 samples)
    static constexpr int kLanes = 8;
    static constexpr int kModGain = ModFrame::kGain;   // extra destination: the bus level (Flyby swell)
    static constexpr int kModN = ModFrame::kN;
    static constexpr uint32_t kBaseSeed = EvoLanes::kBaseSeed;
    static constexpr float kVoiceGain = VoiceControls::kVoiceGain;
    static constexpr float kStarGain = 0.3f;   // star level at Star Level 100 %
    static constexpr int kSlots = VoiceEngine::kSlots;   // chord-tone slots per voice (4 sounding + 2 fading)
    static constexpr double kHarmSeg = 2.0;    // harmony step length in evolution segments

    // The modulator phases and the sources' state (ModulationEngine, NebulaModulation.h).
    using ModState = ModulationEngine::ModState;
    using SrcState = ModulationEngine::SrcState;

    // A voice and one of its chord tones: data of the VoiceEngine (NebulaVoiceEngine.h).
    using Slot = VoiceEngine::Slot;
    using Voice = VoiceEngine::Voice;

    // MUTATE (Mutator, NebulaMutator.h): the parameters through this port, live (see the Mutator's notes).
    struct MutPort;   // NebulaPorts.h
    // A press, inside the guard. An example on trial is not part of the sound that mutates; the host re-reads
    // names / values once per press.
    void mutate();
    Mutator mut_;

    // Defined in NebulaParams.h: the parameters (constructor) and the snapshot of one block (readParams()).
    void defineParams();
    void defineLateParams();
    static std::vector<std::string> modDests();
    void fillSnapshot(ParamSnapshot& s) const;
    void fillBus(ParamSnapshot::Bus& b) const;   // the bus group alone (again after the block's events)
    ParamSnapshot snap_{};   // the parameters of the current block (audio thread, and reset())

    // Defined in NebulaControls.h: the block's controls, one function per owner (readParams() calls them in order).
    void readParams(const mpc::ProcessContext* ctx);
    struct BlockRead   // what one part of readParams() leaves for a later one
    {
        const mpc::ProcessContext* ctx = nullptr;   // null in reset()
        double bpm = 120.0;                         // the block's tempo (120 BPM if none)
        float segLen = 0.0f;                        // the evolution's segment length, s
        bool chords = false;                        // DUO plays the chords: no chord progression, the key is DUO's
    };
    void readQuality(const ParamSnapshot& ps); void readColourGrain(const ParamSnapshot& ps); void readVoice(const ParamSnapshot& ps);
    void readEffects(const ParamSnapshot& ps, BlockRead& r); void readHarmony(const ParamSnapshot& ps, BlockRead& r);
    void readInserts(const ParamSnapshot& ps); void readWater(const ParamSnapshot& ps, double bpm); void readSpace(const ParamSnapshot& ps);
    void readBrass(const ParamSnapshot& ps); void readMovement(const ParamSnapshot& ps, const BlockRead& r);
    void readRoutes(const ParamSnapshot& ps); void readStars(const ParamSnapshot& ps, double bpm);
    void readTransport(const ParamSnapshot& ps, const BlockRead& r); void readBlackHole(const ParamSnapshot& ps);
    void applyMacros(int frames);
    void layoutUnison();

    // Defined in NebulaControlTicks.h: the evolution buttons, the CAPTURE hash, the control ticks.
    void handleEvoControls(); uint32_t soundHash() const; uint32_t soundHashCached(); void evolveTick(bool advance);
    void modTick(bool advance);   // the ModulationEngine's tick, with what it gets from Nebula
    void starTick(); void renderStars(float* outL, float* outR, int from, int n, int phase);
    void starTrigger(int64_t k, float lvl = 1.0f, bool euc = false);   // 1.61: + level, Euclid hit (no Star Density)
    void waterTick(); void harmonyTick(); void colourSnapshot(Colour::Tick& t); void assignTones(Voice& v, bool snapNow);
    void snapControls();
    // Defined in NebulaState.h.
    void publishEvo(); void readPub(uint32_t* w) const; void adoptEvoState();
    static void packEvo(const EvoState& e, uint32_t* w); static void readEvo(const uint8_t* p, EvoState& e);

    // The voices, HOLD, allocation and the Express input (VoiceEngine, NebulaVoiceEngine.h). The engine asks for
    // the live HOLD / Hold Mode, DUO's chosen voice, the Voices limit, and the synthesis start / release of a note
    // through this port, at the moment the note plays.
    struct VoicePort;   // NebulaPorts.h
    // The synthesis (VoiceSynth, NebulaVoiceSynth.h) reaches the rest of Nebula through this port.
    struct SynthPort;   // NebulaPorts.h
    VoiceEngine vox_;
    void startVoice(int n, int vel, bool held);
    void releaseHeld();
    void publishHeld() { vox_.publishHeld(); }
    float pressureTarget() const { return vox_.pressure(prsCurve_); }

    // Defined in NebulaVoices.h: the MIDI of a block (decoded here, into the engine) and the synthesis.
    void handleHoldControls(const mpc::ProcessContext& ctx); void handleMidi(const mpc::MidiEvent& ev);
    void handleExpress(const mpc::MidiEvent& ev); void noteOn(int n, int vel); void noteOff(int n); void allNotesOff();
    void startSound(Voice& v, bool wasSounding);   // a note on a voice the engine chose
    void releaseVoice(Voice& v, bool fade); void setEnv(Voice& v, float rel);
    void controlTick(); void render(mpc::ProcessContext& ctx, int from, int to);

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
    // 1.19 (Phase 26): mod-matrix / Express values of the Grain and Strings destinations, one
    // entry per FX tick (like colRing_); the stages read them when they latch on the 128 grid.
    GrainCloud::Mod grainRing_[kRing];
    SympStrings::Mod strRing_[kRing];
    void stageModSnapshot();
    TextureBank texBank_;                                  // 1.20 Texture files (constructor / prepare)
    // The control code's own state (NebulaControlState.h): the Constellation, the Black Hole, the rhythm grid, the
    // Water clock.
    StarField stars_;
    BhControl bh_;
    RhythmClock rhythm_;
    WaterClock water_;
    void rhythmTick();
    // 1.62 Cosmos (NebulaCosmos.h; audio thread). cosTick() once per chunk after waterTick(), only while
    // COSMOS is on or the stage still sounds; cosHz_ = Hz of the key's notes (0 = not in the key), rebuilt
    // when the key changes (cosSig_), cosGen_ counts the rebuilds.
    float cosHz_[128] = {};
    uint64_t cosSig_ = ~0ull;
    int cosGen_ = 0;
    void cosTick();
    bool keyTable();               // 1.64: rebuilds cosHz_ when the key changes (Cosmos, Endless, Satellite); true if it did
    bool keyDrone_ = false;        // 1.64: keyTable(): a note sounds (gate or Hold)
    // 1.67 City (NebulaCity.h; audio thread). cityTick() once per chunk after skyTick(), only while CITY is on or
    // the stage still sounds; it shares the key table (keyTable()) and the root.
    void cityTick();
    // 1.64 Endless + Satellite (NebulaSky.h; audio thread). skyTick() once per chunk after cosTick(), only
    // while one of them is on or still sounds.
    void skyTick();
    std::atomic<int> texMissing_{-1};                      // slot whose project file is missing (-1 none)
    std::string texMissingName_;                           // its name (UI thread: kept in the state)
    float texKeyHz(const Voice& v) const;   // NebulaVoices.h
    int texSlotOf(const char* file) const { const int i = texBank_.find(file); return i < 0 ? 0 : i; }
    std::atomic<int> writeRun_{-1};
    std::atomic<bool> lastMutBtn_{false}, lastBackBtn_{false}, lastFwdBtn_{false};   // MUTATE / MUT BACK / MUT FWD as last written
    int quality_ = kQNormal;
    EffectsEngine effects_;   // the bus effects (NebulaEffects.h)

    // The movement (ModulationEngine, NebulaModulation.h): the mod matrix, sources, Express, macros, POWER, Flyby,
    // into a ModFrame per control tick (mod_.frame()). A loaded project's phases / sources wait in StateStage.
    ModulationEngine mod_;
    // What the engine asks of Nebula during a tick (see NebulaModulation.h).
    struct ModPort;   // NebulaPorts.h
    // LFO Div (the table: ModulationEngine::kLfoDivBeats).
    static constexpr int kLfoDivs = ModulationEngine::kLfoDivs, kLfoDivDef = 10;   // default 1/1 (one 4/4 bar)
    // Orbit Div table: bars of the MPC time signature.
    static constexpr int kOrbDivs = Evolution::kOrbDivs, kOrbDivDef = 3;     // default 4 bars (bars: Evolution)
    bool macroSettledPrev_ = false;   // 1.50.3: the mood macros settled (the mix rule: FxControls::mixLegacy)
    bool lastFlyBtn_ = false;   // FLYBY: every press (a change of the switch) starts a pass

    // The step clock of Strum / Arp and the chord progression at this control tick.
    VoiceClock voiceClock() const { return {starSong_, ppqPerSample_, blockPpq_, beatsPerBar_, clock_, blockClock_}; }
    // CPU Guard (runtime only, never saved; NebulaCpuGuard.h). Level 0 = no cap; readParams() applies the level.
    static constexpr int kGuardMax = CpuGuard::kMax;
    static constexpr int kGuardUni[kGuardMax + 1] = {kMaxUni, 5, 3, 2, 1};
    static constexpr int kGuardVox[kGuardMax + 1] = {kMaxVoices, kMaxVoices, kMaxVoices, 6, 4};
    CpuGuard guard_;
    // Would this level cap anything? Unison and Voices read live after the block (its events may have
    // written them); the second engine is thinned too while it plays or is being edited.
    bool guardBites(int level) const;   // NebulaPorts.h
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
    // 1.36 mod-matrix / Express routes to the Colour, Texture, Water, Pulse and Strum destinations.
    bool extMod_ = false, pulseExt_ = false;
    float extBase_[7] = {};
    float pulseRing_[kRing] = {};   // 1.36 Pulse route per 32-sample chunk (kRing chunks = 1024 samples >= a block)
    void applyExtMod();
    // 1.55 / 1.68 / 1.69 routes (bases: NebulaControlState.h); the step offsets of the stepped 1.55 ones (hysteresis).
    bool ext155_ = false, ext168_ = false, ext169_ = false;
    Base155 b155_;
    Base168 b168_;
    Base169 b169_;
    int subStep_ = 0, f1Step_ = 0, f2Step_ = 0, shStep_ = 0;
    void apply155();
    void apply168();
    void apply169();
    // 1.80 routes (Cosmos Key / Width, City Scene / Tone, the three effect modes); the stepped ones' step offsets.
    bool ext180_ = false, revRouted_ = false;
    Base180 b180_;
    int scnStep_ = 0, dlyStep_ = 0, ensStep_ = 0, revStep_ = 0, revEff_ = 0;
    void apply180();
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
        if (b != m.bits) { m.bits = b; m.plain = param(i).toPlain(v); m.whole = (int)std::lround(m.plain); }
        return m.plain;
    }
    // 1.82 (CPU): getInt() / getBool() through the same memory, for fillSnapshot() (~200 of them a block, each of which
    // read the parameter's description and rounded twice).
    int iv(int i) const { getA(i); return memo_[i].whole; }
    bool bv(int i) const { return getA(i) >= 0.5f; }
    struct PlainMemo { uint32_t bits = 0xFFFFFFFFu; float plain = 0.0f; int whole = 0; };   // NaN bits: never a value
    mutable PlainMemo memo_[kNumParams];
    int prsCurve_ = 1;   // Press Curve (pressureTarget())
    bool starSong_ = false;   // the transport plays (song position valid): the star, rhythm, loop and Strum clocks follow it

    // 1.53 Black Hole (NebulaControlBh.h; its state: bh_, its layers: NebulaBlackHole.h).
    void bhTick(bool advance);   // control grid, right after modTick()
    void bhApply();              // the effect on the values readParams() read (from bh_.base)
    void bhSpark(int64_t k, float vel, float lv);


    // ---- live performance (LiveEngine, NebulaLive.h): scenes, Journey, set list, SOUNDS page, Quantize, mutes,
    // Swell In, FADE OUT, Safety, Pad Notes, CC Map ----
    // A parameter write that is not a press, not a run, no parameterChanged() (any thread).
    void quiet(int i, float plain) { values_[(size_t)i]->store(param(i).toNormalised(plain), std::memory_order_relaxed); }
    // The LiveEngine reads and writes the parameters live, and asks for what belongs to the rest of Nebula, through
    // this port (see NebulaLive.h).
    struct LivePort;   // NebulaPorts.h
    LiveEngine live_;
    static LiveEngine::Transport liveTransport(const mpc::ProcessContext& ctx);
    // Start of every block / piece (before readParams): glides write their values, bar-quantized actions fire;
    // then the MPC's redraw: at most every 0.1 s on a change (a scene reached, a mute, a pad), every second while
    // gliding (with DUO, duoDisplay() does it).
    void liveTick(const mpc::ProcessContext& ctx);
    void outTick();   // either engine (DUO: duoPiece())
    bool liveMoving(); bool liveWaits(); int64_t liveBarIn(const mpc::ProcessContext& ctx); void liveReset(bool fresh, bool keepView = false);
    void liveEdited(int index); bool livePad(const mpc::MidiEvent& ev); bool liveCc(const mpc::MidiEvent& ev);
    float swellMs(bool newPhrase); void liveOutEnd();
    void progGo(int pr, uint64_t start);   // the set list's, SOUNDS page's, DUO's
    void soundView(int type);              // the page shows this type
    void soundSync(int pr);                // the page goes to program pr
    // The live, DUO and example parameters (parameterChanged()) and their texts (NebulaDuo.h, NebulaDuoPlay.h).
    void liveParamChanged(int index, float plain, bool inRun);
    bool liveText(int index, float plain, std::string& out); bool duoText(int index, float plain, std::string& out);
    uint64_t dispNext_ = 0, dispTick_ = 0;
    std::atomic<bool> dispReq_{false};   // ask the MPC to redraw (any part, any thread)
    int evPos_ = 0;                      // where in the block the event being handled is (Swell In)
    int padBaseNow() const   // the first note of Pad Notes (-1 = Off)
    {
        static const int kPadBase[6] = {-1, 0, 12, 24, 36, 48};
        return kPadBase[clamp(getInt(kPadNotes), 0, 5)];
    }

    // ---- 1.74 / 1.77 DUO (NebulaDuo.h, NebulaDuoPlay.h; its data: DuoState, NebulaDuoState.h) ----
    Nebula& engine(bool bed) { return bed != ((view_.load(std::memory_order_acquire) & kSoloTwo) != 0) ? *two_ : *this; }
    Nebula& soloE() { return engine(false); }
    Nebula& bedE() { return engine(true); }
    Nebula& shown(int i);
    bool duoRuns() const
    {
        return !inner_ && (bedSt_.load(std::memory_order_relaxed) != 0 || view_.load(std::memory_order_relaxed) != 0 || getBool(kDuo)
                           || setReq_.load(std::memory_order_relaxed) || setSt_.load(std::memory_order_relaxed) != 0 || msgLeft_ > 0);
    }
    int sndShown() const { return live_.soundShown(); }
    static int fromChords(int lead) { return lead == 3 ? 2 : lead + 1; }   // DUO Chords -> Chords By (Follow: the chord stays, on Pads)
    float seamSec() const { return under_ && bedSounds() ? std::max(2.0f, get(kSeamless)) : get(kSeamless); }
    // Host calls, projects and presets (NebulaDuo.h).
    static VstIntPtr hostCall(AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr value, void* ptr, float opt);
    static void hostSet(AEffect* e, VstInt32 index, float value);
    static float hostGet(AEffect* e, VstInt32 index);
    VstIntPtr hostSave(void** out);
    bool hostLoad(const uint8_t* data, size_t size);
    static bool chunkScan(const uint8_t* data, size_t size, size_t& end, std::vector<std::pair<std::string, size_t>>& at);
    void chunkLoad(Nebula& e, const uint8_t* data, size_t size, const std::vector<Over>& over);
    void overGlobals(std::vector<Over>& o) const;
    void stashLoad(Nebula& e);
    bool bedPicked() const;
    // Making engines (bedM_ held, never the audio thread); the screen; the key; SET AS BED; As Played (NebulaDuo.h).
    bool bedMake(int job); void engineFresh(Nebula& e); static void bedJob(void* self); void duoPrepare();
    bool editTo(bool bed); void viewShow(); void say(int msg); void duoDisplay(int n);
    static uint16_t duoScale(int scale); static void duoChordPcs(uint16_t mask, int c, int* o); int duoDegree(int note);
    void duoKeepKey();   // either engine
    void setTick(Nebula& s); void setSwap();
    void bedRole(bool bed); bool chordTake(); void chordStart(); void chordStop(bool fade); void chordPut(int note, int vel);
    void chordPublish(); void bedHold(); void duoMode(Nebula& b, bool fresh);
    // The audio thread (NebulaDuoPlay.h): the outer instance; Auto and the pairs; the BED (this engine is the BED:
    // under_; As Played holds its chord, chord_; else, isBed_, six voices play the chords of the key); the texts.
    void duoPiece(mpc::ProcessContext& ctx); void duoMidi(mpc::ProcessContext& ctx, Nebula& s, Nebula* b, bool want);
    bool duoTakes(const mpc::MidiEvent& ev, Nebula& s, bool ready); void duoOut(float* L, float* R, int n, bool mix);
    void duoSend(int chord, int vel, int at); void newChordEnd(); void chordPadTap(Nebula* b);
    int duoLead(const mpc::ProcessContext& ctx, int chord, bool tap, bool fresh, bool next);
    void pairInit(); void pairGo(int p, uint64_t start); void pairCheck();
    bool bedSounds() const; void bedEvent(const mpc::MidiEvent& ev); void bedTick(); void bedVoices(bool hit);
    void bedSet(int r, int note, bool hit); void bedGlide(Voice& v); void bedMod(float* raw) const;
    float bedOscSnap(int note, int semi) const;
    std::string chordName(int c) const;
    mpc::MidiEvent bedMidi_[kMaxMidiEvents];         // the BED's MIDI of one piece (duoMidi())
    int bedMidiN_ = 0;

    // ---- 1.76 modulation examples (NebulaExample.h; their data: ExampleState, NebulaDuoState.h) ----
    static void exParams(int slot, int lfo, int* p);
    void exDrop(); void exOff(); void exGo(int e); void exTick(); void exChanged(int index, float plain); void exReset();
    void exSave(std::vector<uint8_t>& out) const; void exLoad(const uint8_t* d, size_t size);
};

// Member function definitions, by responsibility.
#include "NebulaPorts.h"        // the ports the engines get, and their wrappers
#include "NebulaExample.h"      // 1.76 modulation examples
#define NEBULA_PARAM_DEFS
#include "NebulaParams.h"       // parameter definitions, the snapshot fill
#include "NebulaSetup.h"        // constructor, prepare(), reset()
#include "NebulaState.h"        // extra state save / load, parameterChanged, formatValue
#include "NebulaControls.h"     // readParams, mood macros, unison layout, the routes
#include "NebulaControlBh.h"    // the Black Hole's control code
#include "NebulaControlTicks.h" // evolution, the movement tick, stars, rhythm grid, the layers' ticks, harmony
#include "NebulaVoices.h"       // Hold system, MIDI, voice allocation, synthesis, render
#include "NebulaDuo.h"          // DUO: host calls, projects, making engines, the key, SET AS BED, live routing
#include "NebulaDuoPlay.h"      // DUO on the audio thread: pieces, MIDI, the BED, the texts

// 1.77: MPC_PLUGIN_ENTRY with Nebula's own host calls on top (Nebula::create(), NebulaDuo.h).
extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)
{
    if (host != nullptr && host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f) == 0) return nullptr;
    return Nebula::create(host);
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
