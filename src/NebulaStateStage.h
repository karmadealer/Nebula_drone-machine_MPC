// Nebula - the state exchanged between the threads: a loaded project waiting for the audio thread to adopt it
// (reset()), and the evolution snapshot the audio thread publishes for the value texts and the state save.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// A base of class Nebula (Nebula.cpp), declared before it: the fields are Nebula's own, used by NebulaState.h (save,
// load, adoption, the published words) and reset() (NebulaSetup.h). The format itself is StateCodec's.
#pragma once

#include "NebulaTypes.h"
#include "NebulaStateCodec.h"
#include "NebulaModulation.h"
#include "NebulaVoiceEngine.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

struct StateStage
{
    static constexpr int kPubMod = 16;         // publish words 16..25 live ModState, 26..35 captured
    static constexpr int kPubStar = 36;        // words 36..37 live star clock, 38..39 captured
    static constexpr int kPubWater = 40;       // 1.36: words 40..41 live Water clock, 42..43 captured
    static constexpr int kPubSrc = 44;         // 1.44: words 44..54 live SrcState, 55..65 captured, 66 captured flag
    static constexpr int kSrcWords = ModulationEngine::kSrcWords;
    static constexpr int kPubWords = 67;
    static constexpr size_t kSrcBytes = ModulationEngine::kSrcBytes;   // one SrcState in the extra state
    static constexpr size_t kModBytes = ModulationEngine::kModBytes;   // one ModState in the extra state

    // Staged state (UI -> audio thread); the held-note snapshot (audio -> UI thread) is the VoiceEngine's.
    std::atomic<uint32_t> stagedSeq_{0};
    std::atomic<bool> loadingState_{false};
    uint32_t adoptedSeq_ = 0;
    // 1.13.1: extra state loaded but not yet adopted by the audio thread (reset()): a save in
    // between returns these bytes, not the stale published snapshot. UI / host thread only.
    std::vector<uint8_t> loadedExtra_;
    std::atomic<bool> loadedPending_{false};
    int stagedNotes_[VoiceEngine::kMaxHeld] = {}, stagedVels_[VoiceEngine::kMaxHeld] = {}, stagedCount_ = 0;
    // Evolution snapshot (seqlock) and status for the value texts; staged evolution state.
    std::atomic<uint32_t> pubSeq_{0};
    std::atomic<uint32_t> pub_[kPubWords] = {};
    std::atomic<int> statusSnap_{0};
    std::atomic<uint32_t> genSnap_{0};
    EvoState stagedEvo_, stagedCap_;
    uint32_t stagedCapHash_ = 0;
    bool stagedHasEvo_ = false, stagedCapValid_ = false;
    uint32_t stagedSchema_ = StateCodec::kSchemaVersion;   // the schema of the loaded project (adoptEvoState())
    // The movement's: the modulator phases / sources of a loaded project (until reset() adopts them); a capture with
    // sources = one made since 1.44 (a 1.37-1.43 project's capture has none: RECALL leaves the sources running, as it
    // did then).
    ModulationEngine::ModState stagedMod_, stagedModCap_;
    ModulationEngine::SrcState stagedSrc_, stagedSrcCap_;
    bool stagedHasSrc_ = false, stagedSrcCapValid_ = false, stagedHasMod_ = false;
};
