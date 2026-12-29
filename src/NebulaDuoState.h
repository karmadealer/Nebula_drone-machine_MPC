// Nebula - the data of DUO (the second engine and its chords) and of the modulation examples.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Bases of class Nebula (Nebula.cpp), declared before it. DUO (NebulaDuo.h, NebulaDuoPlay.h) and the examples
// (NebulaExample.h) are host-level code of Nebula, not engines: their functions are Nebula's members and use these
// fields as Nebula's own, on either instance (the outer one reaches the other through two_, the other one the outer
// one through top_). Only the data is here; the functions are declared in the class.
#pragma once

#include "mpc_plugin.h"
#include "NebulaParams.h"
#include "NebulaTypes.h"
#include "NebulaVoiceEngine.h"
#include "NebulaModulation.h"
#include "NebulaDuoLead.h"
#include "NebulaTexture.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

class Nebula;

// ---- 1.74 / 1.77 DUO ----
struct DuoState
{
    DuoState(Nebula* self, Nebula* top) : inner_(top != nullptr), top_(top ? top : self) {}

    static constexpr int kRoles = 6;                 // bass, three of the triad, colour, top
    static constexpr int kDuoKey[4] = {NebulaParamIds::kRoot, NebulaParamIds::kScale, NebulaParamIds::kTuning,
                                       NebulaParamIds::kPlanet};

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
    std::vector<uint8_t> chunkOut_, stash_;          // stash_: the BED of a project that DUO has not used yet (bedM_)
    Note stashNt_[VoiceEngine::kMaxVoices];
    int stashN_ = 0;
    int stashProg_ = 0;                              // BED Sound as that project had it (bedM_)
    std::atomic<bool> played_{false};
    uint8_t globalAt_[NebulaParamIds::kNumParams] = {};
    // Making engines (bedM_ held, never the audio thread).
    std::mutex bedM_;
    std::atomic<int> bedSt_{0};                      // 0 off, 1 asked for, 2 ready (the audio thread's), 3 no memory
    std::atomic<int> job_{kJobResume};
    std::atomic<const Nebula*> making_{nullptr};
    double bedRate_ = 0.0;
    bool bedHas_ = false;                            // the resting BED has a sound of its own (bedM_)
    uint8_t bedLoad_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};    // a loaded project's voicing (bedM_)
    // Audio thread.
    nebduo::AutoWalk duoAuto_;
    int leadMode_ = 0, leadVel_ = 90;
    bool leadTap_ = false;
    bool leadNext_ = false;                          // 1.81 Chord Bars Taps: a tap asks for the progression's next chord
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
    float duoBuf_[2][NebulaGrid::kFxTick] = {};
    // bedMidi_ (the BED's MIDI of a piece, sized by the host's kMaxMidiEvents): in the class.
    std::atomic<bool> duoWait_{false};               // BED Sound waits for the bar line (text)
    std::atomic<uint32_t> duoPub_[2] = {{0xFFFFFFFFu}, {0xFFFFFFFFu}};   // the notes of the roles (project)

    // Either engine.
    bool duoKey_ = false, duoKeyOk_ = false;         // DUO is on: programs leave the key alone
    float duoKeyN_[4] = {};
    bool bare_ = false, engOnly_ = false;            // no output stage / a reset that leaves the shared output stage alone
    std::atomic<bool> keepG_{false};                 // a preset for this engine only: the shared values stay
    std::atomic<bool> adopting_{false};
    uint8_t loadVoicing_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const nebula::TextureBank* texShare_ = nullptr;
    // This engine is the BED (under_). As Played: an ordinary Nebula that holds its chord (chord_); else isBed_: six
    // voices play the chords of the key.
    bool under_ = false, isBed_ = false;
    Note chord_[VoiceEngine::kMaxVoices];
    int chordN_ = 0;
    std::atomic<uint32_t> chordPub_[5] = {};         // count, then note | vel << 8, two a word
    std::atomic<bool> chordNew_{false};              // a project's chord waits in chordIn_
    std::atomic<uint32_t> chordIn_[5] = {};
    int role_[kRoles] = {-1, -1, -1, -1, -1, -1};    // the voice of each role (-1 = silent)
    uint8_t bedSaved_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};   // a project's voicing for the first chord
    int bedChord_ = 0, bedUp_ = 0, bedAlloc_ = -1;
    uint16_t bedMask_ = 0, bkMask_ = 0x05AD;         // the chord / the scale, above the key's root
    int bkRoot_ = 0, bkTuning_ = 0, bkPlanet_ = 0, bkOct_ = 0;
    bool bkPedal_ = true;
    float bkGlide_ = 1500.0f, drama_ = 0.5f, dramaT_ = 0.5f, bloom_ = 0.0f, bloomT_ = 0.0f, roomDark_ = 0.0f;
    uint32_t bedSig_ = 0;
};

// ---- 1.76 modulation examples ----
struct ExampleState
{
    static constexpr int kExSlots = 6, kExNoRoom = 7, kExVals = 7, kExKeepReq = 100;
    static_assert(kExSlots == ModulationEngine::kExSlots, "the example slots of the snapshot and the engine");
    std::atomic<int> exReq_{-1}, exSlot_{0}, exLfo_{0}, exOn_{0};
    std::atomic<float> exBak_[kExVals] = {};
    std::atomic<bool> exGlide_{false};
};
