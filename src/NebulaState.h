// Nebula - extra state (save / load, evolution publish / staging), parameterChanged, formatValue.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. Moved verbatim in 1.12.4 (Phase 12).
#pragma once

// ----- state --------------------------------------------------------------
// Layout (little endian): "NEBX", u32 schema version,
//   v2: u8 count, count x {u8 note, u8 velocity}
//   v3: u8 1, live EvoState {u32 varSeed, u32 gen, f64 t, f32 filtPh, f32 wowPh, f32 flPh},
//       u8 captured (0/1), [captured EvoState, u32 hash]
//   v5: + u16 current program (so the preset name comes back with the project)
//   v6: + u8 1, live ModState {f64 lfo[4], f64 gravity} (cycles), captured ModState (zeros
//       when nothing is captured)
//   v7: + u8 1, f64 live Constellation step clock, f64 captured one (steps)
//   v12: + u8 1, u32 MUTATE press counter
//   v13: same layout (marks the 1.13 tempo-sync parameters)
//   v18: + u8 1, u8 length, Texture file name ("" = an empty slot): the slot is found again by
//        name, a missing file plays the built-in texture (and its name is kept for the next save)
//   v20: + u8 1, u8 steps, u8 position, steps x {u16 n, n x {u16 parameter, f32 before, f32 after}}
//        (1.23 MUTATE history, oldest step first, normalised values of the parameters it changed)
//   v30: + u8 1, f64 live Water clock, f64 captured one
//   v37: + u8 1, live SrcState {f64 Lorenz x, y, z, f64 Vox LFO phase, f32 walk, f32 smoothed walk,
//        u32 walk step counter}, u8 captured (0/1), captured SrcState (1.44: Chaos / Walk / Vox LFO in
//        CAPTURE / RECALL and the project; older projects: none, the sources keep running as before)
inline void Nebula::saveExtraState(std::vector<uint8_t>& out)
{
    // 1.13.1: loaded but not yet applied by the audio thread: save what was loaded (as Nebula FX).
    if (loadedPending_.load(std::memory_order_acquire))
    {
        out.insert(out.end(), loadedExtra_.begin(), loadedExtra_.end());
        return;
    }
    const char magic[4] = {'N', 'E', 'B', 'X'};
    out.insert(out.end(), magic, magic + 4);
    put32(out, kSchemaVersion);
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

    uint32_t w[kPubWords];
    readPub(w);
    out.push_back(1);
    for (int i = 0; i < 7; ++i) put32(out, w[i]);
    out.push_back((uint8_t)(w[7] ? 1 : 0));
    if (w[7]) for (int i = 8; i < kPubMod; ++i) put32(out, w[i]);
    const int prog = currentProgram();
    out.push_back((uint8_t)(prog & 0xFF)); out.push_back((uint8_t)(prog >> 8));
    out.push_back(1);
    for (int i = kPubMod; i < kPubStar; ++i) put32(out, w[i]);
    out.push_back(1);
    for (int i = kPubStar; i < kPubStar + 4; ++i) put32(out, w[i]);
    out.push_back(1);
    put32(out, mutCount_.load(std::memory_order_relaxed));
    // v18: the file of the selected Texture slot (or the project's missing file, still missing).
    std::string tn;
    const int ts = getInt(kTexSlot);
    if (ts == texMissing_.load(std::memory_order_relaxed)) tn = texMissingName_;
    else if (ts >= 0 && ts < TextureBank::kSlots) tn = texBank_.name[ts];
    if (tn.size() > 255) tn.resize(255);
    out.push_back(1);
    out.push_back((uint8_t)tn.size());
    out.insert(out.end(), tn.begin(), tn.end());
    // v20: the MUTATE history (waits for a press in progress).
    const bool locked = histLock();
    out.push_back(1);
    out.push_back((uint8_t)histN_);
    out.push_back((uint8_t)histPos_);
    auto putF = [&](float f) { uint32_t b; std::memcpy(&b, &f, 4); put32(out, b); };
    for (int k = 0; k < histN_; ++k)
    {
        const MutStep& e = hist_[k];
        int c = 0;
        for (int i = 0; i < kNumParams; ++i) c += e.before[i] != e.after[i];
        out.push_back((uint8_t)c); out.push_back((uint8_t)(c >> 8));
        for (int i = 0; i < kNumParams; ++i)
            if (e.before[i] != e.after[i])
            {
                out.push_back((uint8_t)i); out.push_back((uint8_t)(i >> 8));
                putF(e.before[i]); putF(e.after[i]);
            }
    }
    // v30: the Water clock, live and captured.
    out.push_back(1);
    for (int i = kPubWater; i < kPubWater + 4; ++i) put32(out, w[i]);
    // v37 (1.44): the mod sources, live, then a captured flag and the captured ones.
    out.push_back(1);
    for (int i = kPubSrc; i < kPubSrc + kSrcWords; ++i) put32(out, w[i]);
    out.push_back((uint8_t)(w[kPubSrc + 2 * kSrcWords] ? 1 : 0));
    for (int i = kPubSrc + kSrcWords; i < kPubSrc + 2 * kSrcWords; ++i) put32(out, w[i]);
    // v43 (1.60): the eight scenes (normalised values of every parameter; a scene uses the sound ones).
    out.push_back(1);
    out.push_back(8);
    out.push_back((uint8_t)(kNumParams & 0xFF)); out.push_back((uint8_t)(kNumParams >> 8));
    for (int s = 0; s < 8; ++s)
    {
        const bool has = scnHas_[s].load(std::memory_order_acquire);
        out.push_back(has ? 1 : 0);
        if (has) for (int i = 0; i < kNumParams; ++i) putF(scn_[s][i].load(std::memory_order_relaxed));
    }
    // v52 (1.74): the notes of the BED's chord.
    out.push_back(1);
    out.push_back((uint8_t)kRoles);
    for (int r = 0; r < kRoles; ++r) out.push_back((uint8_t)(top_->duoPub_[r >> 2].load(std::memory_order_relaxed) >> (8 * (r & 3))));
    exSave(out);   // v54 (1.76)
    if (locked) mutating_.store(false, std::memory_order_release);
}

inline void Nebula::loadExtraState(const uint8_t* data, size_t size)
{
    if (size < 8 || std::memcmp(data, "NEBX", 4) != 0) return;
    loadingState_.store(true, std::memory_order_release);
    const uint32_t v = get32(data + 4);
    // 1.68: the destination lists grew 41 -> 49 choices (Express 42 -> 49, POWER kept at 41). A scene and the
    // MUTATE history store normalised values: one saved before schema 50 is read through its old list (scenes:
    // schema >= 43, all with 41 choices; the history only from schema 41 on, where the lists had 41 choices for
    // certain: older entries are read as before).
    auto oldDest = [&](int i, float o) -> float
    {
        // 1.69: 49 -> 56 choices (every list): one saved at schema 50 is read through the 49-choice list.
        // 1.76: 56 -> 57 (Volume): likewise up to schema 53.
        if (v >= 54) return o;
        int n = 0;
        const int mod = v >= 51 ? Move::kDest175 : v >= 50 ? Move::kDest168 : Move::kDest167;
        const int ex = v >= 50 ? mod : Move::kDest167 + (v >= 47 ? 1 : 0);
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 1) n = mod;
        else if (i >= kMac1DstA && i <= kMacLast && ((i - kMac1DstA) & 1) == 0) n = mod;
        else if (i >= kPrsDst1 && i < kPrsDst1 + 8 && ((i - kPrsDst1) & 1) == 0) n = ex;
        if (n == 0) return o;
        const int idx = clamp((int)std::lround(clamp(o, 0.0f, 1.0f) * (float)(n - 1)), 0, n - 1);
        return param(i).toNormalised((float)idx);
    };
    exSlot_.store(0, std::memory_order_release);   // 1.76: the project's (v54) or none
    uint8_t voicing[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};   // 1.74
    int count = 0;
    size_t pos = 8;
    if (v >= 2 && size >= 9)
    {
        count = data[8] > kMaxHeld ? kMaxHeld : data[8];
        if (size < 9 + (size_t)count * 2) count = (int)((size - 9) / 2);
        for (int i = 0; i < count; ++i)
        {
            stagedNotes_[i] = data[9 + 2 * i] & 0x7F;
            stagedVels_[i] = clamp((int)data[10 + 2 * i], 1, 127);
        }
        pos = 9 + (size_t)count * 2;
    }
    stagedCount_ = count;
    uint32_t mutLoaded = 0;
    // 1.23: the MUTATE history of the project (v20; older projects: empty), set at the end.
    struct HistEntry { int n; uint16_t idx[kNumParams]; float b[kNumParams], a[kNumParams]; };
    std::vector<HistEntry> histIn;
    int histPosIn = 0;
    stagedHasEvo_ = false; stagedCapValid_ = false; stagedHasMod_ = false; stagedHasStar_ = false;
    stagedHasWater_ = false;
    stagedHasSrc_ = false; stagedSrcCapValid_ = false;   // 1.44
    for (auto& h : scnHas_) h.store(false, std::memory_order_release);   // 1.60: the project's scenes (v43) or none
    if (v >= 3 && size >= pos + 1 + 28 && data[pos] == 1)
    {
        readEvo(data + pos + 1, stagedEvo_);
        stagedHasEvo_ = true;
        pos += 1 + 28;
        if (size >= pos + 1 && data[pos] == 1 && size >= pos + 1 + 32)
        {
            readEvo(data + pos + 1, stagedCap_);
            stagedCapHash_ = get32(data + pos + 1 + 28);
            stagedCapValid_ = true;
            pos += 1 + 32;
        }
        else pos += 1;
        // v5: the program the project was using. Select it so the MPC shows its name, then
        // put back the parameter values just loaded from the chunk (the user's edits win).
        if (v >= 5 && size >= pos + 2)
        {
            int prog = (int)data[pos] | ((int)data[pos + 1] << 8);
            // 1.48: a 1.47 or older project stores the old program number (see orderPrograms()).
            if (v < 38 && prog >= 0 && prog < (int)legacyProg_.size()) prog = legacyProg_[(size_t)prog];
            if (prog != currentProgram() && prog >= 0 && prog < numPrograms())
            {
                float vals[kNumParams];
                for (int i = 0; i < kNumParams; ++i) vals[i] = getNormalised(i);
                setProgram(prog);
                for (int i = 0; i < kNumParams; ++i) setNormalised(i, vals[i]);
            }
            pos += 2;
        }
        // v6: LFO and Gravity phases, live and captured.
        if (v >= 6 && size >= pos + 1 + 2 * kModBytes && data[pos] == 1)
        {
            readMod(data + pos + 1, stagedMod_);
            readMod(data + pos + 1 + kModBytes, stagedModCap_);
            stagedHasMod_ = true;
            pos += 1 + 2 * kModBytes;
            // v7: Constellation step clock, live and captured.
            if (v >= 7 && size >= pos + 17 && data[pos] == 1)
            {
                stagedStar_ = readF64(data + pos + 1);
                stagedStarCap_ = readF64(data + pos + 9);
                stagedHasStar_ = true;
                pos += 17;
                // v12: MUTATE press counter (the next press continues the same sequence).
                if (v >= 12 && size >= pos + 5 && data[pos] == 1)
                {
                    mutLoaded = get32(data + pos + 1);
                    pos += 5;
                    // v18: Texture file name -> its slot now (files may have been added / removed).
                    if (v >= 18 && size >= pos + 2 && data[pos] == 1 && size >= pos + 2 + data[pos + 1])
                    {
                        const std::string tn(reinterpret_cast<const char*>(data + pos + 2), data[pos + 1]);
                        const int at = texBank_.find(tn);
                        if (at >= 0)
                        {
                            if (at != getInt(kTexSlot)) set(kTexSlot, (float)at);
                            texMissing_.store(-1, std::memory_order_relaxed);
                        }
                        else if (!tn.empty())
                        {
                            texMissingName_ = tn;
                            texMissing_.store(getInt(kTexSlot), std::memory_order_relaxed);
                        }
                        pos += 2 + data[pos + 1];
                        // v20: MUTATE history. Read whole or not at all (a damaged block = empty).
                        if (v >= 20 && size >= pos + 3 && data[pos] == 1)
                        {
                            const int steps = std::min((int)data[pos + 1], kHist);
                            size_t q = pos + 3;
                            bool ok = data[pos + 2] <= steps;
                            for (int k = 0; k < steps && ok; ++k)
                            {
                                if (size < q + 2) { ok = false; break; }
                                HistEntry e;
                                e.n = (int)data[q] | ((int)data[q + 1] << 8);
                                q += 2;
                                if (e.n > kNumParams || size < q + (size_t)e.n * 10) { ok = false; break; }
                                for (int j = 0; j < e.n; ++j, q += 10)
                                {
                                    const int i = (int)data[q] | ((int)data[q + 1] << 8);
                                    const float fb = getF(data + q + 2, 0.0f, 1.0f), fa = getF(data + q + 6, 0.0f, 1.0f);
                                    if (i >= kNumParams) { ok = false; break; }
                                    e.idx[j] = (uint16_t)i; e.b[j] = fb; e.a[j] = fa;
                                    if (v >= 41) { e.b[j] = oldDest(i, fb); e.a[j] = oldDest(i, fa); }   // 1.68
                                }
                                histIn.push_back(e);
                            }
                            if (ok) histPosIn = data[pos + 2];
                            else histIn.clear();
                            // v30: Water clock, live and captured (after a whole history only).
                            if (ok && v >= 30 && size >= q + 17 && data[q] == 1)
                            {
                                stagedWater_ = readF64(data + q + 1);
                                stagedWaterCap_ = readF64(data + q + 9);
                                stagedHasWater_ = std::isfinite(stagedWater_) && std::isfinite(stagedWaterCap_)
                                                  && std::fabs(stagedWater_) < 1.0e15 && std::fabs(stagedWaterCap_) < 1.0e15;
                                // v37 (1.44): the mod sources, live and captured (after the Water clock).
                                const size_t r = q + 17;
                                if (v >= 37 && size >= r + 2 + 2 * kSrcBytes && data[r] == 1)
                                {
                                    stagedHasSrc_ = readSrc(data + r + 1, stagedSrc_);
                                    stagedSrcCapValid_ = stagedHasSrc_ && data[r + 1 + kSrcBytes] == 1
                                                         && readSrc(data + r + 2 + kSrcBytes, stagedSrcCap_);
                                    // v43 (1.60): the scenes. A parameter the project does not have yet
                                    // (a later version saved fewer) takes its default.
                                    size_t z = r + 2 + 2 * kSrcBytes;
                                    if (v >= 43 && size >= z + 4 && data[z] == 1)
                                    {
                                        const int ns = std::min((int)data[z + 1], 8);
                                        const int np = (int)data[z + 2] | ((int)data[z + 3] << 8);
                                        z += 4;
                                        for (int s = 0; s < ns && size >= z + 1; ++s)
                                        {
                                            const bool has = data[z++] == 1;
                                            if (!has) continue;
                                            if (size < z + (size_t)np * 4) break;
                                            for (int i = 0; i < kNumParams; ++i)
                                                scn_[s][i].store(i < np ? getF(data + z + (size_t)i * 4, 0.0f, 1.0f)
                                                                        : param(i).toNormalised(param(i).def), std::memory_order_relaxed);
                                            // 1.66: Rev Mode grew a third choice (Vast); a scene stores normalised
                                            // values, so one saved before keeps its Classic / Lush (index / 1).
                                            if (v < 48)
                                            {
                                                const float o = scn_[s][kRevMode].load(std::memory_order_relaxed);
                                                scn_[s][kRevMode].store(param(kRevMode).toNormalised(o >= 0.5f ? 1.0f : 0.0f),
                                                                        std::memory_order_relaxed);
                                            }
                                            if (v < 54)   // 1.68 / 1.69 / 1.76: the destinations, through their 41- / 42- / 49- / 56-choice lists
                                                for (int i = 0; i < kNumParams && i < np; ++i)
                                                {
                                                    const float o = scn_[s][i].load(std::memory_order_relaxed);
                                                    const float d = oldDest(i, o);
                                                    if (d != o) scn_[s][i].store(d, std::memory_order_relaxed);
                                                }
                                            scnHas_[s].store(true, std::memory_order_release);
                                            z += (size_t)np * 4;
                                        }
                                        // v52 (1.74): the BED's voicing.
                                        if (v >= 52 && size >= z + 2 + (size_t)kRoles && data[z] == 1 && data[z + 1] == kRoles)
                                        {
                                            for (int q2 = 0; q2 < kRoles; ++q2) voicing[q2] = data[z + 2 + (size_t)q2];
                                            z += 2 + (size_t)kRoles;
                                            if (v >= 54) exLoad(data + z, size - z);   // 1.76: the example on trial
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    stagedLegacy_ = v < 3;
    stagedPreHarm_ = v < 4;
    stagedPreMood_ = v < 5;
    stagedPreMove_ = v < 6;
    stagedPreStar_ = v < 7;
    stagedPreExpr_ = v < 8;
    stagedPreRev_ = v < 9;
    stagedPreQual_ = v < 10;
    stagedPreCol_ = v < 11;
    stagedPreMut_ = v < 12;
    stagedPreSync_ = v < 13;
    stagedPreMorph_ = v < 14;
    stagedPreGrain_ = v < 15;
    stagedPreSpec_ = v < 16;
    stagedPreStr_ = v < 17;
    stagedPreTex_ = v < 18;
    stagedPreWater_ = v < 19;
    stagedPreLock_ = v < 21;
    stagedPreMono_ = v < 22;
    stagedPrePulse_ = v < 23;
    stagedPreStrum_ = v < 24;
    stagedPreFilt_ = v < 25;
    stagedPreShim_ = v < 26;
    stagedPreSubh_ = v < 27;
    stagedPreXfm_ = v < 28;
    stagedPreAmp_ = v < 29;
    stagedPreWsync_ = v < 30;
    stagedPreSrc_ = v < 31;
    stagedPreMacro_ = v < 32;
    stagedPreProg_ = v < 33;
    stagedPreLoop_ = v < 34;
    stagedPreBin_ = v < 35;
    stagedPreDia_ = v < 36;
    stagedPreOrder_ = v < 38;
    stagedPreGuard_ = v < 39;
    stagedPreBh_ = v < 40;
    stagedPreXy_ = v < 41;
    stagedPreSparks_ = v < 42;
    stagedPreLive_ = v < 43;
    stagedPreRhy_ = v < 44;
    stagedPreCos_ = v < 45;
    stagedPreX3_ = v < 46;
    stagedPreX4_ = v < 47;
    stagedPreX5_ = v < 48;
    stagedPreCity_ = v < 49;
    stagedPreDuo_ = v < 52;
    sceneShown_.store(getInt(kScene), std::memory_order_relaxed);
    // The counter is used only by mutate(), on the thread that presses MUTATE: set it here.
    mutCount_.store(mutLoaded, std::memory_order_relaxed);
    lastMutBtn_.store(getBool(kMutate), std::memory_order_relaxed);
    // 1.23: the loaded MUT BACK / FWD values are not presses; the history is the project's. A
    // step's untouched parameters hold the loaded values on both sides (never written by it).
    lastBackBtn_.store(getBool(kMutBack), std::memory_order_relaxed);
    lastFwdBtn_.store(getBool(kMutFwd), std::memory_order_relaxed);
    if (histLock())
    {
        histN_ = (int)histIn.size();
        histPos_ = histN_ > 0 ? histPosIn : 0;
        for (int k = 0; k < histN_; ++k)
        {
            MutStep& e = hist_[k];
            for (int i = 0; i < kNumParams; ++i) e.before[i] = e.after[i] = getNormalised(i);
            for (int j = 0; j < histIn[(size_t)k].n; ++j)
            {
                e.before[histIn[(size_t)k].idx[j]] = histIn[(size_t)k].b[j];
                e.after[histIn[(size_t)k].idx[j]] = histIn[(size_t)k].a[j];
            }
        }
        histPublish();
        mutating_.store(false, std::memory_order_release);
    }
    // 1.23: the state load's in-order run ends here, so the next write (a press of the parameter
    // after the last one the project has) is never mistaken for part of it.
    writeRun_.store(-1, std::memory_order_relaxed);
    loadedExtra_.assign(data, data + size);
    // 1.74 projects (schema 52) do not have the 1.75 parameters: defaults. Done here, once (adoptEvoState() may run again
    // for the same project); the layout is the same, so the copy becomes schema 53. DUO Chords needs nothing although its
    // list grew: the framework also stores the plain value and goes by it when the two no longer agree.
    if (v == 52 && !keepG_.load(std::memory_order_acquire))
    {
        for (int i = kDuoProg; i < kExample; ++i) quiet(i, param(i).def);
        loadedExtra_[4] = 53;
    }
    // 1.75 and older: no modulation example (the copy keeps its schema: its scenes use the 56-choice lists).
    if (v < 54) for (int i = kExample; i <= kExKeep; ++i) quiet(i, param(i).def);
    std::memcpy(loadVoicing_, voicing, sizeof loadVoicing_);   // 1.77: hostLoad() makes the BED (NebulaDuo.h)
    loadedPending_.store(true, std::memory_order_release);
    stagedSeq_.fetch_add(1, std::memory_order_acq_rel);
    loadingState_.store(false, std::memory_order_release);
}

// 1.10: the framework's setProgram() writes a program's values in parameter order, 0 to the
// last value it has (Shim Intvl, just before Quality), synchronously. When such a complete
// in-order run reaches Shim Intvl, apply the Colour values of the current program (they come
// after Quality, which a program never changes). A state load writes every parameter in order
// too: its own Colour values follow and win. No other side effects (parameter 0 is nudged
// by the host on every load: it only starts a run).
//
// 1.11 MUTATE: a write of the MUTATE switch that changes its value and is NOT part of such an
// in-order run (state load, program restore) is a press: mutate() runs right here, on the
// thread that wrote the switch (the MPC's UI thread for a touch or a Q-Link). The framework
// allows set() from any thread (atomics); process() never writes parameters.
inline void Nebula::parameterChanged(int index, float plain)
{
    const int seq = writeRun_.load(std::memory_order_relaxed);
    if (index == 0) { writeRun_.store(1, std::memory_order_relaxed); return; }
    const bool inRun = index == seq;
    writeRun_.store(inRun ? seq + 1 : -1, std::memory_order_relaxed);
    // 1.60 live controls (scene / set-list taps; the rest is read by the audio thread). A sound
    // parameter set by hand (not a program or a project) means the sound is no longer the scene.
    if (isLive(index)) { liveParamChanged(index, plain, inRun); return; }
    if (!inRun) liveEdited(index);
    // 1.20: choosing a Texture (by hand, a program, a state load) ends a "missing file" fallback;
    // a state load whose file is missing sets it again at the end of loadExtraState().
    if (index == kTexSlot) texMissing_.store(-1, std::memory_order_relaxed);
    // 1.51.1: Loop On (by hand or in a loaded project) or a press of LOOP REC asks the looper's worker
    // for the take buffer now (an atomic flag; the buffer is allocated off this thread).
    if ((index == kLoopOn && plain >= 0.5f) || (index == kLoopRec && !inRun)) looper_.request();
    if (index == kMutate)
    {
        const bool on = plain >= 0.5f;
        const bool was = lastMutBtn_.exchange(on, std::memory_order_relaxed);
        // 1.60 Quantize: while the MPC plays, the press acts at the next bar line (liveTick()).
        if (!inRun && on != was && liveWaits()) { mutReq_.store(true, std::memory_order_release); return; }
        if (!inRun && on != was && !mutating_.exchange(true, std::memory_order_acquire))
        {
            mutate();
            mutating_.store(false, std::memory_order_release);
        }
        return;
    }
    // 1.23 MUT BACK / MUT FWD: a press (same rule as MUTATE) undoes / redoes one history step.
    if (index == kMutBack || index == kMutFwd)
    {
        const bool on = plain >= 0.5f;
        const bool was = (index == kMutBack ? lastBackBtn_ : lastFwdBtn_).exchange(on, std::memory_order_relaxed);
        if (!inRun && on != was && !mutating_.exchange(true, std::memory_order_acquire))
        {
            exOff();   // 1.76
            if (index == kMutBack && histPos_ > 0) histApply(--histPos_, false);
            else if (index == kMutFwd && histPos_ < histN_) histApply(histPos_++, true);
            histPublish();
            mutating_.store(false, std::memory_order_release);
            requestDisplayUpdate();
        }
        return;
    }
    if (!inRun || index != kQuality - 1) return;
    const int pr = currentProgram();
    exDrop();   // 1.76: the slots are the program's (a state load writes its own example later in the run)
    writeRun_.store(-1, std::memory_order_relaxed);   // the Colour / Sync writes below are not a run
    // 1.23: a program (or a state load, which sets its own history afterwards) starts a new history.
    if (histLock()) { histClear(); mutating_.store(false, std::memory_order_release); }
    if (pr >= 0 && pr < (int)colProg_.size())
    {
        for (int k = 0; k < kNumColour; ++k) set(kVowel + k, colProg_[(size_t)pr][(size_t)k]);
        // 1.15: Grain values of the program (default = Grain off) go with the Colour ones.
        for (int k = 0; k < kNumGrain; ++k) set(kGrainMix + k, grainProg_[(size_t)pr][(size_t)k]);
        // 1.18: Strings values of the program (default = Strings off), likewise.
        for (int k = 0; k < kNumStr; ++k) set(kStrMix + k, strProg_[(size_t)pr][(size_t)k]);
        // 1.20: Texture values of the program (default = Texture off), likewise.
        for (int k = 0; k < kNumTex; ++k) set(kTexMix + k, texProg_[(size_t)pr][(size_t)k]);
        // 1.22: Water values of the program (default = Water off), likewise.
        for (int k = 0; k < kNumWater; ++k) set(kWaterOn + k, waterProg_[(size_t)pr][(size_t)k]);
        // 1.25+: late values of the program (default = every late feature off), likewise.
        for (int k = 0; k < kNumLate; ++k)
            if (kLateFirst + k != kLoopOn && kLateFirst + k != kLoopRec && kLateFirst + k != kCpuGuard   // 1.40: performance, kept; 1.49: a setting
                && kLateFirst + k != kCollapse)   // 1.53: a performance button (a program is never a press)
                set(kLateFirst + k, lateProg_[(size_t)pr][(size_t)k]);
        // 1.61: rhythm values of the program (default = every rhythm feature off), likewise.
        for (int k = 0; k < kNumTail; ++k) set(tailParam(k), rhyProg_[(size_t)pr][(size_t)k]);   // 1.62: + Cosmos (1.64: + extras)
    }
    // 1.13: every program is free-running (its LFO Rates and Evo Speed are the sound): Sync Off.
    // A state load writes its own Sync values later in the run, so they win.
    for (int i = kLfo1Sync; i <= kOrbDiv; ++i) set(i, param(i).def);
    // 1.11: resume the run, so the rest of a state load (Quality, Colour, Mutate) still counts
    // as in-order writes and its MUTATE value is never taken for a press.
    writeRun_.store(kQuality, std::memory_order_relaxed);
}

// 1.50 telling values: the 1.21-1.49 text (formatPlain), then, for a continuous parameter, a word for
// what its value does to the sound before the number ("Warm 2.2 kHz"; NebulaText.h tell()
// and its word tables). UI thread only, like every value text: no effect on the sound.
inline bool Nebula::formatValue(int index, float plain, std::string& out)
{
    if (!formatPlain(index, plain, out)) return false;
    if (isLive(index)) return true;   // 1.60: the live texts are complete (NebulaLive.h liveText())
    using namespace nebtext;
    // 1.50.1: a free-running time / rate whose Sync switch is On is not in use (the skin shows it
    // dimmed): it says when it applies, "Free: 2.0 s", instead of a word. Continuous parameters only
    // (the texts of a choice are its list, read once at build time).
    {
        int sync = -1;
        if (index == kStarRate) sync = kStarSync;
        else if (index == kDlyTime) sync = kDlySync;
        else if (index >= kLfo1Rate && index <= kLfo4Rate) sync = kLfo1Sync + 2 * (index - kLfo1Rate);
        if ((sync >= 0 && getInt(sync) == 1) || (index == kTideTime && getInt(kTideBars) != 0))   // 1.64: + Tide Time
        {
            if (std::strlen("Free: ") + out.size() <= kTellMax && tellWidth("Free:") + 0.5f + tellWidth(out.c_str()) <= kTellWidth)
                out.insert(0, "Free: ");
            return true;
        }
    }
    // Nebula-only words (the shared tables are in NebulaText.h).
    static constexpr Word kWDream[3]  = {{35.0f, "Hazy"}, {70.0f, "Dreamy"}, {0.0f, "Afloat"}};
    static constexpr Word kWMemory[3] = {{35.0f, "Faded"}, {70.0f, "Worn"}, {0.0f, "Ancient"}};
    static constexpr Word kWEvoSpd[4] = {{15.0f, "Glacial"}, {40.0f, "Slow"}, {70.0f, "Flowing"}, {0.0f, "Fast"}};
    static constexpr Word kWAmount[3] = {{25.0f, "Subtle"}, {60.0f, "Strong"}, {0.0f, "Wild"}};    // Evo Depth
    static constexpr Word kWMove[3]   = {{25.0f, "Calm"}, {60.0f, "Lively"}, {0.0f, "Restless"}};
    static constexpr Word kWStab[3]   = {{40.0f, "Free"}, {90.0f, "Tonal"}, {0.0f, "Pure"}};
    static constexpr Word kWVar[3]    = {{25.0f, "Close"}, {65.0f, "Varied"}, {0.0f, "New"}};
    static constexpr Word kWOften[3]  = {{25.0f, "Rare"}, {60.0f, "Some"}, {0.0f, "Often"}};       // Harm Drift
    static constexpr Word kWWobble[3] = {{25.0f, "Gentle"}, {60.0f, "Wobble"}, {0.0f, "Wild"}};    // LFO Depth
    static constexpr Word kWMutate[3] = {{25.0f, "Nudge"}, {60.0f, "Change"}, {0.0f, "Wild"}};
    static constexpr Word kWGrav[3]   = {{30.0f, "Light"}, {70.0f, "Strong"}, {0.0f, "Heavy"}};
    static constexpr Word kWFly[3]    = {{30.0f, "Slow"}, {70.0f, "Pass"}, {0.0f, "Whoosh"}};
    static constexpr Word kWDist[3]   = {{30.0f, "Close"}, {70.0f, "Mid"}, {0.0f, "Far"}};
    static constexpr Word kWDrone[2]  = {{50.0f, "Thin"}, {0.0f, "Full"}};
    static constexpr Word kWSpace[2]  = {{50.0f, "Dry"}, {0.0f, "Big"}};
    // 1.53 Black Hole: how close (time slows, pitch falls, then the sound is trapped), how far down, how long.
    static constexpr Word kWHorizon[5] = {{25.0f, "Pull"}, {50.0f, "Slow"}, {75.0f, "Stretch"}, {90.0f, "Falling"}, {0.0f, "Trapped"}};
    static constexpr Word kWRedsh[3]   = {{-9.5f, "Deep"}, {-4.5f, "Fall"}, {0.0f, "Dip"}};
    static constexpr Word kWFall[3]    = {{12.0f, "Fast"}, {30.0f, "Slow"}, {0.0f, "Glacial"}};
    static constexpr Word kWSparks[4]  = {{25.0f, "Rare"}, {60.0f, "Sparse"}, {85.0f, "Often"}, {0.0f, "Shower"}};   // 1.59
    // 1.61 rhythm
    static constexpr Word kWGate[3]    = {{30.0f, "Subtle"}, {70.0f, "Gated"}, {0.0f, "Chopped"}};
    static constexpr Word kWDuck[3]    = {{30.0f, "Breathe"}, {65.0f, "Duck"}, {0.0f, "Pump"}};
    static constexpr Word kWSwing[4]   = {{56.0f, "Light"}, {63.0f, "Swing"}, {68.0f, "Shuffle"}, {0.0f, "Heavy"}};
    static constexpr Word kWChance[3]  = {{40.0f, "Sparse"}, {80.0f, "Loose"}, {0.0f, "Most"}};
    static constexpr Word kWHuman[3]   = {{30.0f, "Tight"}, {65.0f, "Loose"}, {0.0f, "Drunk"}};
    static constexpr Word kWSeqGl[3]   = {{30.0f, "Soft"}, {70.0f, "Glide"}, {0.0f, "Smooth"}};
    static constexpr Word kWAccent[3]  = {{30.0f, "Light"}, {70.0f, "Accent"}, {0.0f, "Strong"}};
    static constexpr Word kWStep[3]    = {{35.0f, "Soft"}, {75.0f, "Mid"}, {0.0f, "Full"}};
    // 1.62 Cosmos
    static constexpr Word kWCosKey[3]  = {{30.0f, "Free"}, {75.0f, "Loose"}, {0.0f, "In key"}};
    static constexpr Word kWWhis[4]    = {{25.0f, "Rare"}, {55.0f, "Some"}, {80.0f, "Often"}, {0.0f, "Storm"}};
    static constexpr Word kWWhFall[3]  = {{1.2f, "Fast"}, {3.0f, "Falling"}, {0.0f, "Slow"}};
    static constexpr Word kWChorus[3]  = {{30.0f, "Distant"}, {65.0f, "Dawn"}, {0.0f, "Storm"}};
    static constexpr Word kWRise[3]    = {{30.0f, "Slow"}, {70.0f, "Rising"}, {0.0f, "Chirps"}};
    static constexpr Word kWPTone[3]   = {{30.0f, "Thump"}, {70.0f, "Tick"}, {0.0f, "Glass"}};
    static constexpr Word kWHiss[3]    = {{30.0f, "Faint"}, {65.0f, "Hiss"}, {0.0f, "Wash"}};
    static constexpr Word kWStatic[3]  = {{30.0f, "Faint"}, {65.0f, "Static"}, {0.0f, "Storm"}};
    // 1.64 extras
    static constexpr Word kWTide[3]    = {{4.0f, "Swell"}, {20.0f, "Tide"}, {0.0f, "Deep tide"}};
    static constexpr Word kWEndless[3] = {{30.0f, "Faint"}, {65.0f, "Endless"}, {0.0f, "Huge"}};
    static constexpr Word kWEndTime[3] = {{10.0f, "Fast"}, {40.0f, "Slow"}, {0.0f, "Glacial"}};
    static constexpr Word kWSat[3]     = {{30.0f, "Faint"}, {65.0f, "Orbit"}, {0.0f, "Near"}};
    static constexpr Word kWSatPace[3] = {{3.0f, "Quick"}, {10.0f, "Slow"}, {0.0f, "Drift"}};
    // 1.65 brass voice
    static constexpr Word kWFAtk[4]    = {{30.0f, "Snap"}, {600.0f, "Brass"}, {3000.0f, "Swell"}, {0.0f, "Slow"}};   // ms
    static constexpr Word kWFFall[3]   = {{300.0f, "Short"}, {3000.0f, "Fall"}, {0.0f, "Long"}};                      // ms
    static constexpr Word kWFSus[3]    = {{30.0f, "Closed"}, {75.0f, "Half"}, {0.0f, "Open"}};
    static constexpr Word kWBite[3]    = {{30.0f, "Soft"}, {65.0f, "Bite"}, {0.0f, "Blip"}};
    static constexpr Word kWVelBr[3]   = {{30.0f, "Subtle"}, {70.0f, "Touch"}, {0.0f, "Full"}};
    static constexpr Word kWKeyTr[3]   = {{35.0f, "Little"}, {70.0f, "Half"}, {0.0f, "Full"}};
    static constexpr Word kWVDelay[3]  = {{0.3f, "Quick"}, {1.0f, "Late"}, {0.0f, "Later"}};                          // s
    // 1.66 effects
    static constexpr Word kWDlySat[3]  = {{30.0f, "Warm"}, {65.0f, "Thick"}, {0.0f, "Dark"}};
    // 1.67 City
    static constexpr Word kWEvRate[4]  = {{25.0f, "Rare"}, {55.0f, "Some"}, {85.0f, "Busy"}, {0.0f, "Riot"}};
    static constexpr Word kWEvMix[5]   = {{15.0f, "Metal"}, {40.0f, "Sparks"}, {58.0f, "Mixed"}, {80.0f, "Fire"}, {0.0f, "Alarm"}};
    static constexpr Word kWCityD[4]   = {{20.0f, "Close"}, {50.0f, "Street"}, {75.0f, "Block"}, {0.0f, "Far"}};
    switch (index)
    {
        case kDrone: case kSpace:   // 50 % = the program as it is
            if (std::lround(plain) == 50) { out = "As set"; return true; }
            tell(index == kDrone ? kWDrone : kWSpace, plain, out);
            return true;
        case kLoopSpeed:            // landmarks of the varispeed
        {
            const int v = (int)std::lround(plain);
            if (v == 50) out = "Half";
            else if (v == 100) out = "Normal";
            else if (v == 200) out = "Double";
            return true;
        }
        case kDream:       tell(kWDream, plain, out); break;
        case kMemory:      tell(kWMemory, plain, out); break;
        case kCutoff:      tell(kWCutoff, plain, out); break;
        case kReso:        tell(kWReso, plain, out); break;
        case kLowCut:      tell(kWLowCut, plain, out); break;
        case kAir:         tell(kWAir, plain, out); break;
        case kNoiseLevel:  tell(kWNoise, plain, out); break;
        case kNoiseTone:   tell(kWNoiseTone, plain, out); break;
        case kDetune:      tell(kWDetune, plain, out); break;
        case kDrift:       tell(kWDrift, plain, out); break;
        case kWow:         tell(kWWow, plain, out); break;
        case kSpread: case kStarWidth: case kGrainSprd: case kStrSpread: case kTexWidth: case kWaterWidth:
            tell(kWWidth, plain, out); break;
        case kDrive:       tell(kWDrive, plain, out); break;
        case kEnsMix:      tell(kWEns, plain, out); break;
        case kDlyFb:       tell(kWDlyFb, plain, out); break;
        case kDlyTone:     tell(kWDlyTone, plain, out); break;
        case kDlyTime:     tell(kWDlyTime, plain, out); break;
        case kRevSize:     tell(kWRoom, plain, out); break;
        case kRevPre:      tell(kWPreDly, plain, out); break;
        case kRevDamp:     tell(kWDamp, plain, out); break;
        case kBloom:       tell(kWBloom, plain, out); break;
        case kShimmer:     tell(kWShimmer, plain, out); break;
        case kRevMix: case kDlyMix: case kGrainMix: case kTexMix: case kStrMix: case kFmtMix: case kResoMix:
            tell(kWMix, plain, out); break;
        case kEvoSpeed:    tell(kWEvoSpd, plain, out); break;
        case kEvoDepth:    tell(kWAmount, plain, out); break;
        case kMovement:    tell(kWMove, plain, out); break;
        case kStability:   tell(kWStab, plain, out); break;
        case kVariation:   tell(kWVar, plain, out); break;
        case kHarmDrift:   tell(kWOften, plain, out); break;
        case kLfoDepth:    tell(kWWobble, plain, out); break;
        case kMutAmt:      tell(kWMutate, plain, out); break;
        case kGravity:     tell(kWGrav, plain, out); break;
        case kFlySpeed:    tell(kWFly, plain, out); break;
        case kFlyDist:     tell(kWDist, plain, out); break;
        case kLfoRate: case kLfo1Rate: case kLfo2Rate: case kLfo3Rate: case kLfo4Rate: case kWalkRate: case kVlfoRate:
            tell(kWRateHz, plain, out); break;
        case kChaosRate:   tell(kWChaos, plain, out); break;   // 1.51.2
        case kFollowTime: case kPrsGlide: tell(kWFollow, plain, out); break;
        case kProgGlide:   tell(kWGlide, plain, out); break;
        case kAttack:      tell(kWAttack, plain, out); break;
        case kRelease:     tell(kWRelease, plain, out); break;
        case kAmpDecay:    tell(kWDecay, plain, out); break;
        case kResoDecay: case kStarLen: tell(kWRing, plain, out); break;
        case kStrDecay:    tell(kWStrRing, plain, out); break;
        case kStrDetune:   tell(kWStrDetune, plain, out); break;
        case kResoBright: case kStrBright: case kStarTone: case kTexTone: tell(kWBright, plain, out); break;
        case kXfmAmt: case kFltFm: tell(kWGrowl, plain, out); break;
        case kXfmTone:     tell(kWHarsh, plain, out); break;
        case kGrainSize:   tell(kWGrainSize, plain, out); break;
        case kGrainDens:   tell(kWGrainDens, plain, out); break;
        case kGrainSpray:  tell(kWSpray, plain, out); break;
        case kDropDens: case kStarDens: tell(kWDensity, plain, out); break;
        case kHorizon:     tell(kWHorizon, plain, out); break;   // 1.53
        case kRedshift:    tell(kWRedsh, plain, out); break;
        case kFallTime:    tell(kWFall, plain, out); break;
        case kSparks:      tell(kWSparks, plain, out); break;   // 1.59
        // 1.62 Cosmos
        case kCosKey:      tell(kWCosKey, plain, out); break;
        case kWhistlers:   tell(kWWhis, plain, out); break;
        case kWhisFall:    tell(kWWhFall, plain, out); break;
        case kMagChorus:   tell(kWChorus, plain, out); break;
        case kChorusRise:  tell(kWRise, plain, out); break;
        case kPulsar:      tell(kWAmount, plain, out); break;
        case kPulsarTone:  tell(kWPTone, plain, out); break;
        case kCosHiss:     tell(kWHiss, plain, out); break;
        case kCosStatic:   tell(kWStatic, plain, out); break;
        case kCosWidth:    tell(kWWidth, plain, out); break;
        // 1.64 extras
        case kTideTime:    tell(kWTide, plain, out); break;
        case kEndless:     tell(kWEndless, plain, out); break;
        case kEndTime:     tell(kWEndTime, plain, out); break;
        case kSatellite:   tell(kWSat, plain, out); break;
        case kSatPace:     tell(kWSatPace, plain, out); break;
        case kSatGlide:    tell(kWSeqGl, plain, out); break;
        // 1.65 brass voice
        case kFenvAtk:     tell(kWFAtk, plain, out); break;
        case kFenvFall:    tell(kWFFall, plain, out); break;
        case kFenvSus:     tell(kWFSus, plain, out); break;
        case kEnvBite:     tell(kWBite, plain, out); break;
        case kVelBright:   tell(kWVelBr, plain, out); break;
        case kKeyTrack:    tell(kWKeyTr, plain, out); break;
        case kVlfoDelay:   tell(kWVDelay, plain, out); break;
        case kDlySat:      tell(kWDlySat, plain, out); break;   // 1.66
        case kEvtRate:     tell(kWEvRate, plain, out); break;   // 1.67
        case kEvtMix:      tell(kWEvMix, plain, out); break;
        case kCityDist:    tell(kWCityD, plain, out); break;
        case kCityWidth:   tell(kWWidth, plain, out); break;
        // 1.61 rhythm
        case kStepGate:    tell(kWGate, plain, out); break;
        case kDuck:        tell(kWDuck, plain, out); break;
        case kSwing:       tell(kWSwing, plain, out); break;
        case kStepChance: case kArpChance: tell(kWChance, plain, out); break;
        case kHuman:       tell(kWHuman, plain, out); break;
        case kSeqGlide:    tell(kWSeqGl, plain, out); break;
        case kRatchet:     tell(kWOften, plain, out); break;
        case kAccent:      tell(kWAccent, plain, out); break;
        default:
            if (index >= kStepLvl1 && index <= kStepLvlLast) tell(kWStep, plain, out);
            break;
    }
    return true;
}

inline bool Nebula::formatPlain(int index, float plain, std::string& out)
{
    if (isLive(index)) return liveText(index, plain, out);   // 1.60 (NebulaLive.h)
    // 1.12 reserved parameters (former output meter): no value to show.
    if (index == kOutL || index == kOutR) { out = "-"; return true; }
    // 1.63: a MUTATE / COLLAPSE press made while the MPC plays waits for the bar line (Quantize): say so.
    {
        const int w = barSnap_.load(std::memory_order_relaxed);
        if ((index == kMutate && (w & 1)) || (index == kCollapse && (w & 2))) { out = "Next bar"; return true; }
    }
    // 1.20: the project's texture file is not in Content/Textures (the built-in texture plays).
    if (index == kTexSlot && (int)std::lround(plain) == texMissing_.load(std::memory_order_relaxed)) { out = "Missing"; return true; }
    // 1.23: how many steps MUT BACK / MUT FWD can still go, once there is a history (before
    // that the default Off / On, so tools still see plain switches, like CAPTURE).
    if (index == kMutBack || index == kMutFwd)
    {
        const int p = histPosSnap_.load(std::memory_order_relaxed), hn = histNSnap_.load(std::memory_order_relaxed);
        if (hn == 0) return false;
        const int k = index == kMutBack ? p : hn - p;
        out = k <= 0 ? "None" : (std::to_string(k) + (k == 1 ? " step" : " steps"));
        return true;
    }
    if (index == kHold)
    {
        const int n = heldCountSnap_.load(std::memory_order_relaxed);
        if (plain < 0.5f) out = "Off";
        else if (n > 0) { out = "Held "; out += (char)('0' + n); }
        else out = "Armed";
        return true;
    }
    // Button value texts show the recall status once there is something to show
    // (before that the default Off/On, so tools still see plain switches).
    if (index == kCapture || index == kRecall)
    {
        const int st = statusSnap_.load(std::memory_order_relaxed);
        if (st == 0) return false;
        out = index == kRecall ? "Ready" : (st == 1 ? "Exact" : "Approx");
        return true;
    }
    if (index == kReEvolve)
    {
        const uint32_t g = genSnap_.load(std::memory_order_relaxed);
        if (g == 0) return false;
        out = "Gen "; out += std::to_string(g % 1000u);
        return true;
    }
    if (index == kLfo1Rate || index == kLfo2Rate || index == kLfo3Rate || index == kLfo4Rate
        || index == kGravRate)
    {
        // Slow rates read better as a period: "0.25 Hz", "40 s", "6.5 min".
        const float sec = index == kGravRate ? plain : 1.0f / std::max(plain, 1.0e-4f);
        char b[16];
        if (index != kGravRate && plain >= 0.1f) std::snprintf(b, sizeof b, "%.2f Hz", plain);
        else if (sec < 60.0f) std::snprintf(b, sizeof b, "%.0f s", sec);
        else std::snprintf(b, sizeof b, "%.1f min", sec / 60.0f);
        out = b;
        return true;
    }
    if (index == kFlyNote)
    {
        static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        const int n = clamp((int)std::lround(plain), 0, 127);
        out = names[n % 12]; out += std::to_string(n / 12 - 2);   // MPC naming: note 36 = C1
        return true;
    }
    if (index == kVowel)
    {
        // "A", "E", ... at the vowels, "A-E 40" in between (40 % of the way to E).
        static const char v[5] = {'A', 'E', 'I', 'O', 'U'};
        const float p = clamp(plain * 0.04f, 0.0f, 4.0f);
        const int i = std::min(3, (int)p);
        const int pct = (int)std::lround((p - (float)i) * 100.0f);
        if (pct <= 2) out = std::string(1, v[i]);
        else if (pct >= 98) out = std::string(1, v[i + 1]);
        else { out = std::string(1, v[i]) + "-" + v[i + 1] + " " + std::to_string(pct); }
        return true;
    }
    // 1.48: a macro says what it does: the word of its first route, "Bright 40 %" (no route: "40 %").
    // 1.57: the XY pad likewise: the word of the first mod slot routed from XY X / XY Y ("Horizon 40 %").
    if ((index >= kMacro1 && index <= kMacro4) || index == kXyX || index == kXyY)
    {
        int d = 0;
        float a = 0.0f;
        if (index == kXyX || index == kXyY)
        {
            const int want = index == kXyX ? Move::kSrcXyX : Move::kSrcXyY;
            for (int m = 0; m < Move::kSlots && d == 0; ++m)
                if (getInt(kM1Src + 3 * m) == want && getInt(kM1Src + 3 * m + 1) != 0 && get(kM1Src + 3 * m + 2) != 0.0f)
                { d = getInt(kM1Src + 3 * m + 1); a = get(kM1Src + 3 * m + 2); }
        }
        else
        {
            const int m = index - kMacro1;
            d = getInt(kMac1DstA + 6 * m);
            a = get(kMac1DstA + 6 * m + 1);
        }
        const int pct = (int)std::lround(clamp(plain, 0.0f, 100.0f));
        if (d <= 0 || d >= Move::kNumDest || a == 0.0f) { out = std::to_string(pct) + " %"; return true; }
        static const char* const w[Move::kNumDest] = {"", "Pitch", "Detune", "Bright", "Reso", "Layer", "Pan", "Wide",
            "Reverb", "Echo", "Shine", "Grain", "Size", "Grain", "Spray", "Strings", "Ring", "Strings",
            "Vowel", "Formant", "Ring", "Texture", "Texture", "Water", "Pulse", "Strum",
            "Horizon",   // 1.53
            "Cross FM", "Tone", "Sub", "Sub", "Sub Div", "Sustain", "Attack", "Release",   // 1.55
            "Filter", "Filter 2", "Filter 2", "Flt FM", "Shimmer", "Shimmer",
            "Power", "Swell", "Tail", "Swell", "Drive", "City", "Events", "Far",   // 1.68
            "Cosmos", "Whistle", "Chirps", "Pulsar", "Hiss", "Static", "Glow",   // 1.69
            "Louder"};   // 1.76
        out = (d == Move::kCutoff && a < 0.0f) ? "Dark" : w[d];
        if (d == Move::kVolume && a < 0.0f) out = "Softer";      // 1.76
        if (d == Move::kAmpAtk && a < 0.0f) out = "Snap";        // 1.68: shorter attacks
        if (d == Move::kCityDistD && a < 0.0f) out = "Near";     // 1.68: the City comes closer
        if (d == Move::kCosToneD && a < 0.0f) out = "Dim";       // 1.69: a darker sky
        out += " "; out += std::to_string(pct); out += " %";
        return true;
    }
    if (index == kStarRange)
    {
        out = std::to_string((int)std::lround(plain)); out += " oct";
        return true;
    }
    if (index == kOsc1Oct || index == kOsc2Oct || index == kChordOct || index == kStarOct)
    {
        const int o = (int)std::lround(plain);
        out = o > 0 ? "+" : ""; out += std::to_string(o); out += " oct";
        return true;
    }
    // 1.21 talking values (NebulaText.h): what a switch / choice does, and the unit of times,
    // frequencies and levels (the MPC does not show the unit label).
    using namespace nebtext;
    switch (index)
    {
        case kHoldMode:
        {
            static const char* const t[4] = {"Normal: pedal", "Latch: holds", "Drone: adds", "Layer: on top"};
            return pick(t, plain, out);
        }
        case kFreeze:     return onOff(plain, "Off", "On: frozen", out);
        case kEvoFreeze:  return onOff(plain, "Off", "On: paused", out);
        case kGrainFrz:   return onOff(plain, "Off", "On: holds", out);
        case kOrbit:      return onOff(plain, "Off", "On: loops", out);
        case kMutHarm:    return onOff(plain, "Off", "On: key too", out);
        case kBinOn:      return onOff(plain, "Off", "On: 3D", out);        // 1.45 (as Nebula FX)
        case kDlySync: case kLfo1Sync: case kLfo2Sync: case kLfo3Sync: case kLfo4Sync: case kOrbSync:
            return sync(plain, out);
        case kStarMode:
        {
            static const char* const t[2] = {"Scale: any", "Chord: drone"};
            return pick(t, plain, out);
        }
        case kPrsCurve:
        {
            static const char* const t[3] = {"Soft: light", nullptr, "Hard: firm"};
            return pick(t, plain, out);
        }
        case kTuning:
        {
            static const char* const t[3] = {nullptr, "Just: pure", "Cosmic: planet"};
            return pick(t, plain, out);
        }
        case kWaterOn:    return onOff(plain, "Off", "On: flows", out);
        case kCosmosOn:   return onOff(plain, "Off", "On: listens", out);   // 1.62
        case kCityOn:     return onOff(plain, "Off", "On: alive", out);     // 1.67
        case kDropSrc:
        {
            static const char* const t[2] = {"Synth: soft", "Real: replica"};
            return pick(t, plain, out);
        }
        case kDropNotes:
        {
            static const char* const t[3] = {"Free: untuned", "Scale: any", "Chord: drone"};
            return pick(t, plain, out);
        }
        case kWaterBed:
        {
            static const char* const t[3] = {nullptr, "Hiss: stream", "Water: real"};
            return pick(t, plain, out);
        }
        case kQuality:    return pick(kQualityText, plain, out);
        case kCpuGuard:   // 1.49: the budget; while it thins, what it has capped
        {
            // The skin shows the fixed texts (the part before ':' on the segments); a host's own
            // parameter view also sees what the guard has capped while it thins ("40 %: Uni 3").
            const int g = clamp((int)std::lround(plain), 0, 3);
            static const char* const idle[4] = {"Off: never thins", "60 %: thins late", "40 %: thins", "25 %: thins early"};
            static const char* const b[4] = {"", "60 %", "40 %", "25 %"};
            static const char* const t[kGuardMax + 1] = {"", ": Uni 5", ": Uni 3", ": Uni 2, 6 vx", ": Uni 1, 4 vx"};
            const int lv = clamp(guardLevelSnap_.load(std::memory_order_relaxed), 0, kGuardMax);
            out = g > 0 && lv > 0 ? std::string(b[g]) + t[lv] : std::string(idle[g]);
            return true;
        }
        case kFreezeMode: return pick(kFreezeModeText, plain, out);
        case kRevMode:    return pick(kRevModeText, plain, out);
        // 1.31 multimode filter.
        case kFltMode:
        {
            static const char* const t[6] = {"LP: smooth", "BP: band", "HP: thin", "Notch: hollow", "Comb: metallic",
                                             "LP24 Warm: deep"};   // 1.65
            return pick(t, plain, out);
        }
        case kFlt2Mode:
        {
            static const char* const t[5] = {"Off", "LP: smooth", "BP: band", "HP: thin", "Notch: hollow"};
            return pick(t, plain, out);
        }
        case kXfmMode:
        {
            static const char* const t[3] = {"Pairs: 1<>2", "Chain: 1>2>3", "Self: osc 2>1"};
            return pick(t, plain, out);
        }
        case kShimMode:
        {
            static const char* const t[4] = {"Normal: rising", "Reverse: backwards", "Swell: blooms", "Both: rev + swell"};
            return pick(t, plain, out);
        }
        case kFltRoute:
        {
            static const char* const t[2] = {"Series: 1 > 2", "Parallel: 1 + 2"};
            return pick(t, plain, out);
        }
        case kFlt2Oct:
        {
            char b[32];
            const float r = std::round(plain * 10.0f) / 10.0f;
            std::snprintf(b, sizeof b, r > 0.0f ? "+%.1f oct" : "%.1f oct", (double)(r == 0.0f ? 0.0f : r));
            out = b;
            return true;
        }
        // 1.35 amp envelope: the curve's character at its landmarks, "One-shot" at Sustain 0.
        case kAtkCurve: case kRelCurve:
        {
            const int v = (int)std::lround(plain);
            if (v == 0) { out = "Natural"; return true; }
            if (index == kAtkCurve && v == 50) { out = "Linear"; return true; }
            if (index == kAtkCurve && v == 100) { out = "Swell"; return true; }
            if (index == kRelCurve && v == 100) { out = "Straight"; return true; }
            if (v == -100) { out = index == kAtkCurve ? "Punchy" : "Fast"; return true; }
            return withUnit(param(index), plain, out);
        }
        // 1.40 Loop: what the looper is doing (the MPC re-reads it on a redraw).
        case kLoopOn:
        {
            // Idle: Off / On (the segment names); busy: Wait (for the bar), Rec, Play; 1.51.1: Loading
            // (1.52.1; "Load" before: the take buffer is being made on first use, a few tens of ms), No
            // RAM (it could not be). 1.52.1: the MPC reads this right after the switch is touched and
            // only again on a redraw, so a "Loading" it has read is remembered (loadShown_) and
            // process() asks for one display update when the buffer is there (it then reads On /
            // Wait / Rec / No RAM); in 1.51.1-1.52.0 "Load" stayed on the screen.
            static const char* kSt[7] = {"", "Wait", "Rec", "Play", "", "Loading", "No RAM"};
            const int st = loopStateSnap_.load(std::memory_order_relaxed);
            if (looper_.loading()) { loadShown_.store(true, std::memory_order_relaxed); out = "Loading"; return true; }
            if (st >= 1 && st <= 3) { out = kSt[st]; return true; }
            if (st == 6) { out = kSt[st]; return true; }   // (5 = Load: read live from the looper above)
            out = plain < 0.5f ? "Off" : "On";
            return true;
        }
        // 1.53 Black Hole: COLLAPSE says what the next press does or what is happening; Redshift 0 keeps
        // the pitch (only darker).
        // Before the first press the plain Off / On (tools see a switch, like CAPTURE); then "Ready"
        // (a press falls in), "Falling", "Inside" (a press bounces back), "Bounce".
        case kCollapse:
        {
            static const char* kSt[4] = {"Ready", "Falling", "Inside", "Bounce"};
            const int st = bhStateSnap_.load(std::memory_order_relaxed);
            if (st < 0) return false;
            out = kSt[clamp(st, 0, 3)];
            return true;
        }
        case kRedshift:
            if (plain > -0.05f) { out = "Darker"; return true; }
            return withUnit(param(index), plain, out);
        case kHorizon: case kSparks: return offAtZero(param(index), plain, out);
        // 1.61 rhythm: Off at 0, "Straight" swing, "Always" chances, "Rest" steps, "16 steps", "+3".
        case kStepGate: case kDuck: case kRatchet: case kAccent: case kHuman:
            return offAtZero(param(index), plain, out);
        case kSwing:
            if (std::lround(plain) <= 50) { out = "Straight"; return true; }
            return withUnit(param(index), plain, out);
        case kStepChance: case kArpChance:
            if (std::lround(plain) >= 100) { out = "Always"; return true; }
            if (std::lround(plain) <= 0) { out = "Never"; return true; }
            return withUnit(param(index), plain, out);
        case kSeqGlide:
            if (std::lround(plain) == 0) { out = "Steps"; return true; }
            return withUnit(param(index), plain, out);
        case kSteps: { const int v = clamp((int)std::lround(plain), 1, 16); out = std::to_string(v) + (v == 1 ? " step" : " steps"); return true; }
        case kEucRotate: { const int v = clamp((int)std::lround(plain), 0, 15); out = v == 0 ? "None" : "+" + std::to_string(v); return true; }
        case kAmpSus:
            if (std::lround(plain) == 0) { out = "One-shot"; return true; }
            return withUnit(param(index), plain, out);
        // 1.30 talking values: wave names, pans, "Off" where 0 switches a layer off, "Mono".
        // (Osc Morph reads its Osc Wave: the MPC refreshes the text when it redraws the page.)
        case kOsc1Morph:  return oscMorph(getInt(kOsc1Wave), plain, out);
        case kOsc2Morph:  return oscMorph(getInt(kOsc2Wave), plain, out);
        case kOsc1Pan: case kOsc2Pan: return pan(plain, out);
        case kRandomness: return randomness(param(index), plain, out);
        case kDream: case kMemory: case kHarmDrift: case kGravity: case kVowelMove: case kFmtMix:
        case kResoMix: case kGrainMix: case kStrMix: case kTexMix: case kPulseAmt: case kStrumAmt:
        case kWaterDepth: case kWaves: case kAbyss: case kSonar: case kSubmerge: case kGrainRev:
        case kMorph: case kShimmer: case kEnsMix: case kDlyMix: case kNoiseLevel: case kSubLevel:
        case kDrive: case kDrift: case kWow: case kEvoDepth: case kMutAmt: case kLfoDepth:
        case kChordLvl: case kFltFm: case kShimBlend: case kSubh1Lvl: case kSubh2Lvl: case kXfmAmt:
            return offAtZero(param(index), plain, out);
        case kSpread: case kStarWidth: case kGrainSprd: case kStrSpread: case kTexWidth: case kWaterWidth:
        case kCosWidth:   // 1.62
            return monoAtZero(param(index), plain, out);
        // 1.62 Cosmos: Off at 0; Cosmos Key "Free" at 0; Cosmos Tone Darker / Flat / Brighter.
        case kWhistlers: case kMagChorus: case kPulsar: case kCosHiss: case kCosStatic: case kCosLvl:
        case kEndless: case kSatellite:   // 1.64
            return offAtZero(param(index), plain, out);
        case kSatGlide:   // 1.64: 0 = the line steps from note to note
            if (std::lround(plain) == 0) { out = "Steps"; return true; }
            return withUnit(param(index), plain, out);
        // 1.65 brass voice: Off at 0 (Flt Env Amt in signed octaves), Sub Shape with its character.
        case kEnvBite: case kVelBright: case kKeyTrack:
            return offAtZero(param(index), plain, out);
        case kFenvAmt:
        {
            const float r = std::round(plain * 10.0f) / 10.0f;
            if (r == 0.0f) { out = "Off"; return true; }
            char b[32];
            std::snprintf(b, sizeof b, r > 0.0f ? "+%.1f oct" : "%.1f oct", (double)r);
            out = b;
            return true;
        }
        case kVlfoDelay:
            if (plain < 0.005f) { out = "Off"; return true; }
            return withUnit(param(index), plain, out);
        case kSubShape:
        {
            static const char* const t[2] = {"Sine: pure", "Parabola: round"};
            return pick(t, plain, out);
        }
        // 1.66 effects: Dly Sat Off at 0, the two modes with their character.
        case kDlySat:
            return offAtZero(param(index), plain, out);
        case kDlyMode:
        {
            static const char* const t[2] = {"Stereo: wide", "Ping-Pong: 2:3"};
            return pick(t, plain, out);
        }
        case kEnsMode:
        {
            static const char* const t[2] = {"Normal: smooth", "Vintage: warble"};
            return pick(t, plain, out);
        }
        case kCosKey:
            if (std::lround(plain) == 0) { out = "Free"; return true; }
            return withUnit(param(index), plain, out);
        // 1.67 City: Level / Event Rate Off at 0, Width Mono at 0, the scene with its place, Tone like Cosmos Tone.
        case kCityLvl: case kEvtRate:
            return offAtZero(param(index), plain, out);
        case kCityWidth:
            return monoAtZero(param(index), plain, out);
        case kCityScene:
        {
            static const char* const t[7] = {"Traffic: street", "Crowd: market", "Wind: gusts", "Holo Hum: tower",
                                             "Plant: refinery", "Neon: signs", "Rooftop: above"};
            return pick(t, plain, out);
        }
        case kCosTone: case kCityTone:
        {
            const int v = (int)std::lround(plain);
            if (v == 50) { out = "Flat"; return true; }
            out = (v < 50 ? "Darker " : "Brighter ") + std::to_string(std::abs(v - 50) * 2) + " %";
            return true;
        }
        case kPulsarRate:
        {
            static const char* kTx[8] = {"0.25 Hz", "0.5 Hz", "CP 1919", "1 Hz", "2 Hz", "4 Hz", "Vela 11 Hz", "Crab 30 Hz"};
            out = kTx[clamp((int)std::lround(plain), 0, 7)];
            return true;
        }
        default: break;
    }
    if (index >= kStepLvl1 && index <= kStepLvlLast && std::lround(plain) == 0) { out = "Rest"; return true; }   // 1.61
    return withUnit(param(index), plain, out);
}

// Snapshot of the evolution state for saveExtraState() (seqlock: audio writes, UI reads).
inline void Nebula::publishEvo()
{
    uint32_t w[kPubWords];
    packEvo(evo_, w);
    w[7] = capValid_ ? 1u : 0u;
    packEvo(cap_, w + 8);
    w[15] = capHash_;
    packMod(mod_, w + kPubMod);
    packMod(modCap_, w + kPubMod + 10);
    packF64(star_.pos, w + kPubStar);
    packF64(starCap_.pos, w + kPubStar + 2);
    packF64((double)waterK_, w + kPubWater);       // 1.36
    packF64((double)waterCap_, w + kPubWater + 2);
    packSrc(getSrc(), w + kPubSrc);                  // 1.44
    packSrc(srcCap_, w + kPubSrc + kSrcWords);
    w[kPubSrc + 2 * kSrcWords] = srcCapValid_ ? 1u : 0u;
    const uint32_t s = pubSeq_.load(std::memory_order_relaxed);
    pubSeq_.store(s + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (int i = 0; i < kPubWords; ++i) pub_[i].store(w[i], std::memory_order_relaxed);
    pubSeq_.store(s + 2, std::memory_order_release);
    genSnap_.store(evo_.gen, std::memory_order_relaxed);
}

inline void Nebula::readPub(uint32_t* w) const
{
    for (int tries = 0; tries < 10000; ++tries)
    {
        const uint32_t s1 = pubSeq_.load(std::memory_order_acquire);
        if (s1 & 1u) continue;
        for (int i = 0; i < kPubWords; ++i) w[i] = pub_[i].load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (pubSeq_.load(std::memory_order_relaxed) == s1) return;
    }
}

inline void Nebula::packEvo(const EvoState& e, uint32_t* w)
{
    uint64_t t; std::memcpy(&t, &e.t, 8);
    w[0] = e.varSeed; w[1] = e.gen; w[2] = (uint32_t)t; w[3] = (uint32_t)(t >> 32);
    std::memcpy(&w[4], &e.filtPh, 4); std::memcpy(&w[5], &e.wowPh, 4); std::memcpy(&w[6], &e.flPh, 4);
}

inline void Nebula::packMod(const ModState& m, uint32_t* w)
{
    for (int i = 0; i < 5; ++i)
    {
        const double d = i < Move::kLfos ? m.lfo[i] : m.grav;
        uint64_t b; std::memcpy(&b, &d, 8);
        w[2 * i] = (uint32_t)b; w[2 * i + 1] = (uint32_t)(b >> 32);
    }
}

// 1.44 SrcState <-> words / bytes: f64 x, y, z, Vox LFO phase, f32 walk, walkS, u32 walk counter.
inline void Nebula::packSrc(const SrcState& s, uint32_t* w)
{
    packF64(s.x, w); packF64(s.y, w + 2); packF64(s.z, w + 4); packF64(s.vlfo, w + 6);
    std::memcpy(&w[8], &s.walk, 4); std::memcpy(&w[9], &s.walkS, 4); w[10] = s.walkN;
}

inline bool Nebula::readSrc(const uint8_t* p, SrcState& s)
{
    auto f64 = [&](const uint8_t* q, double& d)
    {
        const uint64_t b = (uint64_t)get32(q) | ((uint64_t)get32(q + 4) << 32);
        std::memcpy(&d, &b, 8);
        return std::isfinite(d);
    };
    SrcState t;
    bool ok = f64(p, t.x) && f64(p + 8, t.y) && f64(p + 16, t.z) && f64(p + 24, t.vlfo);
    ok = ok && std::fabs(t.x) <= 100.0 && std::fabs(t.y) <= 100.0 && std::fabs(t.z) <= 200.0 && t.vlfo >= 0.0 && t.vlfo < 1.0e6;
    const uint32_t a = get32(p + 32), b = get32(p + 36);
    std::memcpy(&t.walk, &a, 4); std::memcpy(&t.walkS, &b, 4);
    ok = ok && std::isfinite(t.walk) && std::isfinite(t.walkS) && std::fabs(t.walk) <= 1.0f && std::fabs(t.walkS) <= 1.0f;
    t.walkN = get32(p + 40);
    if (ok) s = t;
    return ok;
}

inline Nebula::SrcState Nebula::getSrc() const
{
    SrcState s;
    s.x = lzX_; s.y = lzY_; s.z = lzZ_; s.vlfo = vlfoPh_; s.walk = walk_; s.walkS = walkS_; s.walkN = walkN_;
    return s;
}

inline void Nebula::setSrc(const SrcState& s)
{
    lzX_ = s.x; lzY_ = s.y; lzZ_ = s.z; vlfoPh_ = s.vlfo; walk_ = s.walk; walkS_ = s.walkS; walkN_ = s.walkN;
}

inline void Nebula::packF64(double d, uint32_t* w)
{
    uint64_t b; std::memcpy(&b, &d, 8);
    w[0] = (uint32_t)b; w[1] = (uint32_t)(b >> 32);
}

inline double Nebula::readF64(const uint8_t* p)
{
    const uint64_t b = (uint64_t)get32(p) | ((uint64_t)get32(p + 4) << 32);
    double d; std::memcpy(&d, &b, 8);
    return (std::isfinite(d) && std::fabs(d) < 1.0e12) ? d : 0.0;
}

inline void Nebula::readMod(const uint8_t* p, ModState& m)
{
    for (int i = 0; i < 5; ++i)
    {
        const uint64_t b = (uint64_t)get32(p + 8 * i) | ((uint64_t)get32(p + 8 * i + 4) << 32);
        double d; std::memcpy(&d, &b, 8);
        if (!std::isfinite(d) || d < 0.0 || d > 1.0e9) d = 0.0;
        (i < Move::kLfos ? m.lfo[i] : m.grav) = d;
    }
}

inline void Nebula::put32(std::vector<uint8_t>& out, uint32_t v)
{
    for (int b = 0; b < 4; ++b) out.push_back((uint8_t)(v >> (8 * b)));
}

inline uint32_t Nebula::get32(const uint8_t* p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

inline float Nebula::getF(const uint8_t* p, float lo, float hi)
{
    const uint32_t b = get32(p);
    float f; std::memcpy(&f, &b, 4);
    return std::isfinite(f) ? clamp(f, lo, hi) : lo;
}

inline void Nebula::readEvo(const uint8_t* p, EvoState& e)
{
    e.varSeed = get32(p); e.gen = get32(p + 4);
    const uint64_t t = (uint64_t)get32(p + 8) | ((uint64_t)get32(p + 12) << 32);
    std::memcpy(&e.t, &t, 8);
    if (!std::isfinite(e.t) || e.t < 0.0 || e.t > 1.0e12) e.t = 0.0;
    e.filtPh = getF(p + 16, 0.0f, 0.999999f);
    e.wowPh = getF(p + 20, 0.0f, 0.999999f);
    e.flPh = getF(p + 24, 0.0f, 0.999999f);
    if (e.gen == 0) e.varSeed = kBaseSeed;
}

// Adopt a loaded state (audio thread, from reset()). v1/v2 projects predate evolution:
// Evo Depth goes to 0 so they sound as they did.
inline void Nebula::adoptEvoState()
{
    // 1.77: a preset for one engine of DUO leaves the shared values alone (the resets of old projects below do not).
    float glob[kNumParams];
    const bool keep = keepG_.load(std::memory_order_acquire);
    if (keep) for (int i = 0; i < kNumParams; ++i) glob[i] = getNormalised(i);
    adopting_.store(true, std::memory_order_relaxed);
    if (stagedHasEvo_)
    {
        evo_ = stagedEvo_;
        capValid_ = stagedCapValid_;
        if (capValid_) { cap_ = stagedCap_; capHash_ = stagedCapHash_; }
    }
    else
    {
        evo_ = EvoState();
        capValid_ = false;
        if (stagedLegacy_) set(kEvoDepth, 0.0f);
    }
    // Projects saved before Phase 3 (schema < 4) have no harmony parameters: make them neutral.
    if (stagedPreHarm_)
        for (int i = kDroneVox; i < kMutate; ++i) set(i, param(i).def);
    // Projects saved before Phase 4 (schema < 5): mood macros neutral.
    if (stagedPreMood_)
        for (int i = kDrone; i < kMutate; ++i) set(i, param(i).def);
    // Projects saved before Phase 5 (schema < 6): movement neutral, phases from zero.
    if (stagedPreMove_)
        for (int i = kLfo1Shape; i < kMutate; ++i) set(i, param(i).def);
    if (stagedHasMod_) { mod_ = stagedMod_; modCap_ = stagedModCap_; }
    else { mod_ = ModState(); modCap_ = ModState(); }
    // 1.44: the sources go on from where the project left them; older projects keep the running ones
    // (as before) and their capture has no sources (RECALL leaves them running, as in 1.37-1.43).
    if (stagedHasSrc_) setSrc(stagedSrc_);
    srcCapValid_ = stagedSrcCapValid_;
    srcCap_ = stagedSrcCapValid_ ? stagedSrcCap_ : SrcState();
    // Projects saved before Phase 6 (schema < 7): Constellation off, clock from zero.
    if (stagedPreStar_)
        for (int i = kStarOn; i < kMutate; ++i) set(i, param(i).def);
    // Projects saved before 1.7 (schema < 8): Express routes neutral.
    if (stagedPreExpr_)
        for (int i = kPrsDst1; i < kMutate; ++i) set(i, param(i).def);
    // Projects saved before 1.8 (schema < 9): Rev Mode Classic, Shim Interval +12.
    if (stagedPreRev_)
        for (int i = kRevMode; i < kMutate; ++i) set(i, param(i).def);
    // Projects saved before 1.9 (schema < 10): Quality Normal.
    if (stagedPreQual_)
        for (int i = kQuality; i < kMutate; ++i) set(i, param(i).def);
    // Projects saved before 1.10 (schema < 11): Colour off.
    if (stagedPreCol_)
        for (int i = kVowel; i < kMutate; ++i) set(i, param(i).def);
    // Projects saved before 1.11 (schema < 12): Mutate Amt / Harm at default. Never MUTATE itself
    // (writing the button is a press, see parameterChanged); its counter is reset in loadExtraState().
    if (stagedPreMut_) { set(kMutAmt, param(kMutAmt).def); set(kMutHarm, param(kMutHarm).def); }
    // Projects saved before 1.13 (schema < 13): tempo sync Off (free-running LFOs, Evo Speed).
    if (stagedPreSync_)
        for (int i = kLfo1Sync; i <= kOrbDiv; ++i) set(i, param(i).def);
    // Projects saved before 1.14 (schema < 14): Morph 0 (target at default).
    if (stagedPreMorph_) { set(kMorphTgt, param(kMorphTgt).def); set(kMorph, param(kMorph).def); }
    // Projects saved before 1.15 (schema < 15): Grain off (every Grain param at default).
    if (stagedPreGrain_)
        for (int i = kGrainMix; i < kStageEnd; ++i) set(i, param(i).def);
    // Projects saved before 1.16 (schema < 16): Freeze Mode Classic.
    if (stagedPreSpec_) set(kFreezeMode, param(kFreezeMode).def);
    // Projects saved before 1.18 (schema < 17): Strings off (every Strings param at default).
    if (stagedPreStr_)
        for (int i = kStrMix; i < kStageEnd; ++i) set(i, param(i).def);
    // Projects saved before 1.20 (schema < 18): Texture off (every Texture param at default).
    if (stagedPreTex_)
        for (int i = kTexMix; i < kStageEnd; ++i) set(i, param(i).def);
    // Projects saved before 1.22 (schema < 19): Water off (every Water param at default).
    if (stagedPreWater_)
        for (int i = kWaterOn; i < kStageEnd; ++i) set(i, param(i).def);
    // Projects saved before 1.24 (schema < 21): every MUTATE lock off.
    if (stagedPreLock_)
        for (int i = kLockOsc; i <= kLockMod; ++i) set(i, param(i).def);
    // Projects saved before 1.25 (schema < 22): Mono Bass off (and every later late parameter).
    if (stagedPreMono_)
        for (int i = kLateFirst; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.26 (schema < 23): Pulse 0 (and every later late parameter).
    else if (stagedPrePulse_)
        for (int i = kPulseAmt; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.27 (schema < 24): Strum 0 (and every later late parameter).
    else if (stagedPreStrum_)
        for (int i = kStrumAmt; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.31 (schema < 25): filter LP, filter 2 off (and every later late parameter).
    else if (stagedPreFilt_)
        for (int i = kFltMode; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.32 (schema < 26): Shim Blend 0, Normal (and every later late parameter).
    else if (stagedPreShim_)
        for (int i = kShimBlend; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.33 (schema < 27): subharmonics off, Poly 1:1 (and every later late parameter).
    else if (stagedPreSubh_)
        for (int i = kSubh1Div; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.34 (schema < 28): Cross FM 0 (and every later late parameter).
    else if (stagedPreXfm_)
        for (int i = kXfmAmt; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.35 (schema < 29): Sustain 100 %, curves 0 (and every later late parameter).
    else if (stagedPreAmp_)
        for (int i = kAmpDecay; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.36 (schema < 30): Water Sync Off (and every later late parameter).
    else if (stagedPreWsync_)
        for (int i = kWaterSync; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.37 (schema < 31): source settings at default (and every later one).
    else if (stagedPreSrc_)
        for (int i = kChaosRate; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.38 (schema < 32): macros at 0, routes Off (and every later one).
    else if (stagedPreMacro_)
        for (int i = kMacro1; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.39 (schema < 33): Chord Prog Off (and every later one).
    else if (stagedPreProg_)
        for (int i = kProgPat; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.40 (schema < 34): Loop Off (and every later one).
    else if (stagedPreLoop_)
        for (int i = kLoopOn; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.41 (schema < 35): Binaural Off (and every later one).
    else if (stagedPreBin_)
        for (int i = kBinOn; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.42 (schema < 36): Prog Mode Parallel (and every later one).
    else if (stagedPreDia_)
        for (int i = kProgMode; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.49 (schema < 39): CPU Guard Off (and every later one).
    else if (stagedPreGuard_)
        for (int i = kCpuGuard; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.53 (schema < 40): Black Hole off (and every later one).
    else if (stagedPreBh_)
        for (int i = kHorizon; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.57 (schema < 41): the XY pad at rest (its routes are the project's own slots).
    else if (stagedPreXy_)
        for (int i = kXyX; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.59 (schema < 42): Sparks at its default (50 %).
    else if (stagedPreSparks_)
        for (int i = kSparks; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.60 (schema < 43): every live control at its default (no scene, Off).
    else if (stagedPreLive_)
        for (int i = kLiveFirst; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.61 (schema < 44): every rhythm parameter at its default (off).
    else if (stagedPreRhy_)
        for (int i = kRhyFirst; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.62 (schema < 45): every Cosmos parameter at its default (COSMOS Off, not muted).
    else if (stagedPreCos_)
        for (int i = kCosFirst; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.64 (schema < 46): Mut Dir Random, Tide / Endless / Satellite at their defaults (off).
    else if (stagedPreX3_)
        for (int i = kMutDir; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.65 (schema < 47): Sub Shape Sine, the filter envelope, Vel Bright, Key Track and VLFO
    // Delay at their defaults (off).
    else if (stagedPreX4_)
        for (int i = kSubShape; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.66 (schema < 48): Dly Mode Stereo, Dly Sat 0, Ens Mode Normal.
    else if (stagedPreX5_)
        for (int i = kDlyMode; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.67 (schema < 49): every City parameter at its default (CITY Off, not muted).
    else if (stagedPreCity_)
        for (int i = kCityOn; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.74 (schema < 52): DUO Off, everything of it at its default.
    else if (stagedPreDuo_)
        for (int i = kDuo; i < kNumParams; ++i) set(i, param(i).def);
    // Projects saved before 1.48 (schema < 38): Morph Target holds a 1.47 program number.
    if (stagedPreOrder_)
    {
        const int t = getInt(kMorphTgt);
        if (t >= 0 && t < (int)legacyProg_.size()) set(kMorphTgt, (float)legacyProg_[(size_t)t]);
    }
    // ... and Shim Intvl +12 where Rev Mode is Classic: Classic ignored it before 1.32 (same sound).
    if (stagedPreShim_ && getInt(kRevMode) == 0) set(kShimInt, 0.0f);
    // 1.36: the Water clock continues from the project's (set at the next water tick, after a
    // possible reset of the sample clock); older projects keep the running one.
    if (stagedHasWater_)
    {
        waterK_ = (int64_t)stagedWater_;   // published as loaded until the next tick
        waterLoadK_ = waterK_ + 1; waterCap_ = (int64_t)stagedWaterCap_;
        waterLoadPending_ = true;
    }
    if (stagedHasStar_) { star_.pos = stagedStar_; starCap_.pos = stagedStarCap_; }
    else { star_ = StarState(); starCap_ = StarState(); }
    starLast_ = (int64_t)std::floor(star_.pos);   // the step being loaded has already played
    lastFlyBtn_ = getBool(kFlyBtn);
    forceGlide_ = true;
    if (keep) for (int i = 0; i < kNumParams; ++i) if (globalAt_[i]) values_[(size_t)i]->store(glob[i], std::memory_order_relaxed);
    adopting_.store(false, std::memory_order_relaxed);
}
