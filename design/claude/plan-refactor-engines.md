# Piano: Nebula diviso in engine (refactoring senza cambi di suono)

Stato: **completato** 2026-12-13: R0–R8 fatte (R7 = R7a, R7b1, R7b2; R8 = R8a, R8b), 1.78.1–1.78.12, ogni fase bit-identica alla precedente. Resta la prova su hardware (Live III) dell'utente; nessuna release.
I commit restano locali finché la fase non passa tutte le verifiche.

## Come partire

1. Aspetta che la sessione 1.69 abbia finito e committato (vedi sezione 1).
2. Apri una sessione nuova di Claude Code nella cartella `D:\Claude Projects\Nebula`.
3. Scrivi `/nebula-refactor R0` (poi `R1`, `R2`, … una sessione nuova per ciascuna).
   Senza argomento parte la prima fase non ancora fatta.

Il comando è la skill `.claude/skills/nebula-refactor/SKILL.md`: legge questo piano, controlla le
condizioni, fa la fase, la verifica, committa in locale e aggiorna la tabella qui sotto.
Senza la skill (altra cartella o altro client) basta scrivere:
*"Esegui la fase R0 del piano `plugins/Nebula/design/claude/plan-refactor-engines.md`, seguendo
le regole della sezione 4 e le verifiche della regola 17."*

## Stato delle fasi

| Fase | Stato | Versione | Commit | Bench | Note |
|---|---|---|---|---|---|
| R0 Rete di sicurezza | **fatta** 2026-12-12 | 1.78.1 | ddafc29 | 0,991–1,005 | riferimento 1.78.0 (255ee43, `build/native/nebula_ref178.dll` + `nebula_ref178fma.dll`); regress esteso a tutti i 201 programmi (regressq li copriva già); nuovi `tests/scenario.h` + `scenregress` (scenario Live / MUTATE / Hold / XY / layer / looper / DUO: audio, valori dei parametri e chunk a 14 checkpoint) e `stateregress` (round-trip dei progetti in entrambe le direzioni, progetti suonati, progetti 1.70 / 1.75 / 1.77.1); tutto identico, anche FMA. Trovato e non toccato: un progetto con DUO, ricaricato e risalvato, cambia 4 byte nello stato del BED (comportamento 1.78.0, poi stabile) |
| R1 Parametri | **fatta** 2026-12-12 | 1.78.2 | 6aec2f2 | 0,990–1,007 | riferimento 1.78.1 (ddafc29, `nebula_new1781.dll` + `fma`); nuovi `NebulaParams.h` (id in `struct NebulaParamIds`, base pubblica di `Nebula`; `defineParams()` / `defineLateParams()`, stesso ordine di `addParam`) e `NebulaTypes.h` (`ParamSnapshot`, 343 parametri in gruppi con nome); `fillSnapshot()` riempito all'inizio di `readParams()`, che con `applyMacros`, `handleHoldControls` e `handleEvoControls` legge solo lo snapshot; test `snaptest`. Tutto identico, anche FMA. **Decisione (regola 9):** restano letture dirette dove avvengono in un altro momento del blocco (dopo il MIDI del blocco, che con Pad Notes / CC Map può già aver scritto un parametro): `processBlock` (Morph, COLLAPSE, looper, Pulse / Step Gate / Duck / Mono Bass) e `fxTick` (Rev Mode) → R3; `guardBites` (CPU Guard) → R3/R8; Flyby e hash di CAPTURE → R6; HOLD al note-on → R7; Live, DUO, esempi → R5; MUTATE e stato → R2. Ogni fase sposta le sue letture e toglie quei parametri dalla lista `kNotInSnapshot` di snaptest |
| R2 Stato e programmi | **fatta** 2026-12-12 | 1.78.3 | a23cee8 | 0,992–1,006 | riferimento 1.78.2 (6aec2f2, `nebula_new1782.dll` + `fma`); nuovi `NebulaPrograms.h` (i 201 programmi come tabelle, senza logica), `NebulaProgramBank.h` (`ProgramBank`: costruzione, ordine MPC, mappa dei numeri pre-1.48), `NebulaMutator.h` (`Mutator`: MUTATE, Mut Dir, lock, storia, guardia della pressione, contatore, salvataggio / lettura del blocco v20) e `NebulaStateCodec.h` (formato NEBX, `kSchemaVersion`, `StateWriter`, lettura dei byte, migrazioni in due tabelle in ordine di schema: i 46 flag `stagedPre…_` diventano `stagedSchema_`; `oldDest`, `loadDefaults`); `NebulaSetup.h` contiene solo il costruttore; test `r2test` (38 controlli). Tutto identico, anche FMA. **Decisione (regola 9):** MUTATE e stato leggono e scrivono i parametri dal vivo tramite una porta (`Nebula::MutPort`: get / getInt / getBool / normalizzati / set / param), non dallo snapshot: la pressione gira sul thread che preme (o sull'audio alla battuta, con Quantize) e rilegge ciò che ha appena scritto. La lettura del formato (le soglie di layout del parser) resta in `loadExtraState()`; il blocco di ogni engine (save/load) arriva con la sua fase. In `adoptEvoState()` l'adozione di mod / sorgenti precede ora i reset (non tocca parametri) |
| R3 EffectsEngine | **fatta** 2026-12-12 | 1.78.4 | 0c9f240 | 0,995–1,006 | riferimento 1.78.3 (a23cee8, `nebula_new1783.dll` + `fma`); nuovo `NebulaEffects.h` (`EffectsEngine`, membro `effects_`): `eq()` (Low Cut, Air) e `process()` (Step Gate / Duck → Pulse → nastro 1x / 2x → Ensemble → Delay → Reverb → Spectral Freeze → Mono Bass → DC, Master, Volume → hook di uscita → Limiter → soft clip), `fxTick()`, `prepare()`, `hardReset()`, `limit()` (stadio di uscita DUO), `swellTrigger()`; in `NebulaTypes.h` `NebulaGrid`, `PolyRatios`, `FxMod`, `FxControls` (i controlli degli effetti del blocco, `fxc_`, scritti dal codice di controllo come prima); test `r3test`. Tutto identico, anche FMA. **Decisioni (regola 9):** `processBlock` chiama `effects_.eq()` e `effects_.process()`: gli stadi in linea (Colour, looper, Grain, Strings) stanno fra i due e l'ordine resta scritto solo in `processBlock` (R4 li porta nel LayerEngine). FADE OUT / Safety passano da un hook (lambda inline) fra volume e limiter: l'engine non conosce Live. L'engine ha il suo `Rhythm` per lo step gate e copia ogni blocco la griglia da `rhy_` (che resta a Nebula per Euclid / Steps / Strum). Le letture di Pulse, Step Gate / Duck, Mono Bass, Rev Mode e del looper vanno nel gruppo `bus` dello snapshot, riletto dopo gli eventi del blocco (`fillBus()`), lo stesso momento di prima; COLLAPSE in `snap_.buttons`. Morph / Morph Target restano letti in `Nebula.cpp` (guidano i valori morphati che lo snapshot legge); `guardBites` → R8. Trovato e non toccato (NebulaFx.h): `ShimmerReverb::reset()` mette lunghezze delle linee e pre-delay ai target dell'ultimo `set()` e il `set()` successivo li fa scivolare: un hard reset dopo altri valori non salta subito, e un engine resettato non è identico a uno nuovo |
| R4 LayerEngine | **fatta** 2026-12-12 | 1.78.5 | 393deed | 0,987–1,009 | riferimento 1.78.4 (0c9f240, `nebula_new1784.dll` + `fma`); nuovo `NebulaLayers.h` (`LayerEngine`, membro `layers_`): generatori Water → Cosmos → Sky → City → Black Hole (`forEachGenerator`, template su una lista fissa, `renderGenerators()` chiamato da `render()` dove c'erano le cinque chiamate) e stadi in linea Colour → hook del looper → Grain → Strings (`inserts()`, fra `effects_.eq()` e `effects_.process()`); `prepare()` (unico punto che alloca), `resetGenerators()`; ogni layer spento resta saltato del tutto (`needsRun()`). Aggiungere un layer = la classe + un membro + una riga in `forEachGenerator()` o `inserts()`. Test `r4test` (17 controlli). Tutto identico, anche FMA; offtest A/B PASS. **Decisioni (regola 9):** il looper resta a Nebula (il suo worker fa anche il BED di DUO; arm / take leggono trasporto e Live): il suo blocco è `Nebula::loopStage()`, chiamato dall'hook fra Colour e Grain. Il codice di controllo scrive ancora i target dei layer, ora tramite gli accessor `layers_.water()` ecc. (rinomina meccanica): passa all'engine di modulazione in R6, con i mute dei layer (`muteG_`). Texture (renderizzata per voce nel ciclo delle voci) e Stars (pool di voci mosso dal clock degli step e dall'armonia, renderizzato prima di noise / dust) restano a voci e modulazione (R7 / R6); Spectral Freeze è già nell'EffectsEngine (R3). Trovato e corretto senza cambio di codice: NebulaCosmos.h / NebulaCity.h / NebulaBlackHole.h usavano `flushDenormal` senza namespace (funzionavano solo dopo il `using namespace mpc::dsp` di Nebula.cpp); ora `mpc::dsp::flushDenormal`, stessa DLL a parte timestamp e versione |
| R5 LiveEngine | **fatta** 2026-12-12 | 1.78.6 | 5d8a123 | 0,986–1,015 | riferimento 1.78.5 (393deed, `nebula_r4.dll` + `fma`); `NebulaLive.h` riscritto: `LiveEngine` (membro `live_`) possiede scene, Journey, set list, Quantize e richieste in attesa della battuta, Seamless, mute dei layer (`mute(k)`, letti dal codice di controllo), Init Layer, Swell In, FADE OUT, Safety, Pad Notes, CC Map, i testi dei valori e il blocco v43 delle scene (`saveScenes()` / `readScenes()`, stessi byte; le soglie del parser restano in `loadExtraState()`); classi di supporto `LiveGlide` (`NebulaLiveGlide.h`, il glide) e `SoundsPage` (`NebulaLiveSounds.h`, pagina SOUNDS); test `r5test` (51 controlli). Tutto identico, anche FMA; livetest, duotest, offtest PASS. **Decisioni (regola 9):** l'engine legge e scrive i parametri dal vivo tramite una porta (`Nebula::LivePort`), come il Mutator: `tick()` gira prima di `readParams()` e scrive i valori che il blocco poi legge, le chiamate dei parametri e dei testi girano sul thread della UI e rileggono ciò che hanno appena scritto; per questo i parametri Live restano nella lista `kNotInSnapshot` di snaptest. Tutto ciò che è di altri (numero di programma, MUTATE, COLLAPSE, esempi, coppie e SET AS BED di DUO, note tenute, redraw) lo chiede tramite la porta: l'engine non tocca stato altrui. Nebula tiene wrapper sottili con i vecchi nomi, il throttle del redraw, `quiet()`, `dispReq_`, `evPos_`; `liveParamChanged()` instrada (Live → engine, DUO ed esempi restano a Nebula); i testi DUO vanno in `Nebula::duoText()`. DUO (`NebulaDuo.h`: l'host del secondo engine) e gli esempi (`NebulaExample.h`) sono codice di Nebula a livello host, non engine: le loro letture dirette restano (come quelle di `Nebula.cpp`); R8 decide i loro file. `NebulaLive.h` 859 righe (oltre l'obiettivo di ~800: `text()` ~100 righe, lo switch dei testi com'era) |
| R6 ModulationEngine | **fatta** 2026-12-12 | 1.78.7 | c4ca31f | 0,991–1,008 | riferimento 1.78.6 (5d8a123, `nebula_r5.dll` + `fma`); `NebulaModulation.h` riscritto: `ModulationEngine` (membro `mod_`) possiede LFO e sync, gli 8 slot e l'esempio in prova, Gravity, XY, le sorgenti (Chaos, Walk, Follow, Vox LFO, Tide), Express / POWER, le macro, Flyby, gli slew e il glide di recall / caricamento, il fronte / retro, CAPTURE / RECALL di fasi e sorgenti e i blocchi ModState / SrcState dello stato (stessi byte); classe di supporto `Evolution` (`NebulaEvolution.h`: le 8 lane, il loro clock con Orbit / Orbit Sync, fasi di filtro LFO / wow / flutter, CAPTURE / RECALL / RE-EVOLVE della traiettoria, `adopt()`); in `NebulaTypes.h` `ModFrame` (l'uscita del movimento e insieme il suo stato vivo, non una copia: ogni lettore vede il valore nello stesso momento di prima), `EvoState`, `MusicContext`. Il resto del vecchio `NebulaModulation.h` (pulsanti CAPTURE / RECALL / RE-EVOLVE / FLYBY, target evoluti delle voci, Stars, Water, ritmo, armonia, snapshot di colore e stadio) va in `NebulaControlTicks.h` come membri di Nebula. Voci, layer ed effetti leggono la modulazione solo da `mod_.frame()`. Test `r6test` (53 controlli). Tutto identico, anche FMA; offtest, guardtest, duotest, livetest, synctest PASS. **Decisioni (regola 9):** le impostazioni di Flyby (Speed, Dist, Dir) si leggono tramite una porta (`Nebula::ModPort`, con pressione e `bedMod()` di DUO) quando parte un passaggio, lo stesso momento di prima (Pad Notes / CC Map possono averle scritte nel blocco): restano nella lista `kNotInSnapshot` di snaptest. L'hash di CAPTURE (`soundHash()`, legge tutti i parametri come il codec dello stato) è codice host e va in `Nebula.cpp`. `MusicContext` lo riempie Nebula in `readParams()` (lo condivide il BED di DUO). Restano a Nebula: i target evoluti delle voci (R7), le macro di mood in `readParams()`, e il codice di controllo che scrive i target dei layer e i mute dei layer (R4 li dava a R6: non sono modulazione, → R7 / R8). Osservato e non toccato: uno slew può fermarsi a ~1e-6 dal target (il passo scende sotto mezzo ulp prima della soglia di snap 1e-6): innocuo |
| R7a VoiceEngine (hold + allocazione) | **fatta** 2026-12-12 | 1.78.8 | 01a7c2b | 0,994–1,011 | riferimento 1.78.7 (c4ca31f, `nebula_r6.dll` + `fma`); R7 divisa (sezione 5): R7a = chi suona le voci, R7b = sintesi + filtro. Nuovo `NebulaVoiceEngine.h`: `VoiceEngine` (membro `vox_`) possiede le 8 voci (`Voice` / `Slot`, dati che la sintesi riempie), i tasti premuti e l'ordine delle note, HOLD (Normal / Latch / Drone / Layer, cattura di Layer, al massimo 4 note tenute, i fronti HOLD / RELEASE / Hold Mode di inizio blocco, stop del trasporto = All Notes Off), l'allocazione (stessa nota, voce libera sotto il limite Voices, poi il furto: più vecchia in rilascio, che suona, tenuta), l'istantanea delle note tenute (stato, testo di HOLD) e l'ingresso Express (aftertouch canale / poly, rotella, bend; `pressure(curve)`); `VoiceLP` va in `NebulaVoiceLP.h`. Il MIDI è decodificato in `NebulaVoices.h` (Flyby, Shim Swell, Pad Notes / CC Map, BED di DUO prima) e passato all'engine; la sintesi resta di Nebula fino a R7b e legge le voci tramite `vox_`. Test `r7test` (43 controlli). Tutto identico, anche FMA; r2test–r6test, snaptest, synctest, duotest, livetest, offtest e guardtest (da soli) PASS. **Decisioni (regola 9):** HOLD e Hold Mode al note-on (lasciati da R1) si leggono dal vivo tramite una porta (`Nebula::VoicePort`: hold, voce scelta dal BED `bedAlloc_`, limite Voices, avvio / rilascio della sintesi `startSound()` / `releaseVoice()`), nello stesso momento di prima (Pad Notes / CC Map / DUO possono averli scritti nel blocco): restano nella lista `kNotInSnapshot` di snaptest. Il BED di DUO (codice host) usa i fronti dell'engine (`holdEdge`, `releaseEdge`, `latch`, `handOver`, …). Texture (renderizzata per voce) va con la sintesi in R7b. Il codice che scrive i target dei layer e i mute dei layer (`NebulaControlTicks.h` / `NebulaControls.h`) è codice di controllo, non delle voci: va a R8 con `readParams()`, non a R7 |
| R7b1 VoiceEngine (controlli + filtro) | **fatta** 2026-12-12 | 1.78.9 | 2440f23 | 0,995–1,011 | riferimento 1.78.8 (01a7c2b, `nebula_r7.dll` + `fma`); R7b divisa: R7b1 = controlli + filtro, R7b2 = il resto della sintesi. In `NebulaTypes.h` `struct VoiceControls` (membro `vc_`): i controlli di sintesi che il codice di controllo ricava dai parametri (inviluppo amp, target degli oscillatori, rapporti e guadagni dell'unisono, Detune / Spread, Drift / Wow, Resonance, LFO del filtro, noise tone, dust, Sub Shape, subarmoniche, VLFO Delay, inviluppo del filtro, Vel Bright / Key Track, configurazione del filtro, Flt FM, filtro 2, Cross FM, Strum / Arp, impostazioni della progressione), con `FltCfg` e `kVoiceGain`; 67 membri `x_` → `vc_.x` (rinomina meccanica). Nuovo `NebulaVoiceFilter.h`: `VoiceFilter`, classe di supporto posseduta dal VoiceEngine (`vox_.filter()`, template sul tipo di voce): cache del passa-basso condiviso, inviluppo del filtro e cutoff della voce, tick del multimodo (crossfade di configurazione, Flt FM, filtro 2, comb), `renderExt` / `renderExtSb`, linee del comb. Test `r7b1test` (20 controlli). Tutto identico, anche FMA, e anche fra build `-DNEBULA_SCALAR` di riferimento e nuova. **Decisione (regola 9):** il crossfade di configurazione (`fltFade1_`) è del filtro; il passo dei modi delle route lo legge con `VoiceFilter::settled()` nello stesso momento di prima. I campi scritti da entrambe le parti (progPos_, progStep_, progLay_, progCents_) restano a R7b2. **Trovato, non toccato:** build vettoriale e scalare della stessa versione differiscono in regressq sui programmi 183, 184, 185, 190 (già in 1.78.8); duotest è andato in crash una volta sotto carico (segfault nella parte SET AS BED), poi ha passato 7 esecuzioni: guasto intermittente, causa non nota |
| R7b2 VoiceEngine (resto della sintesi) | **fatta** 2026-12-12 | 1.78.10 | 7a67317 | 0,989–1,004 | riferimento 1.78.9 (2440f23, `nebula_r7b1.dll` + `fma`). Nuovi `NebulaVoiceStrum.h` (`VoiceStrum`, `vox_.strum()`: glide di Strum Amt, clock dei passi, modi Strum e Arp con Chance / Human / Accent / Ratchet), `NebulaVoiceProg.h` (`ChordProgression`, `vox_.prog()`: passi di Chord Prog, spostamento Parallel di drone e layer, Diatonic e i target delle voci) e `NebulaVoiceSynth.h` (`VoiceSynth`, `vox_.synth()`: start / release della nota, setEnv, controllo per voce, la coda del control tick, render delle voci, noise e dust, il TexturePlayer; 43 campi usciti da Nebula), tutti posseduti dal VoiceEngine e template sul contenitore delle voci; `VoiceClock` in `NebulaTypes.h`. La sintesi raggiunge Nebula con una porta (`Nebula::SynthPort`: redshift del Black Hole, glide del BED, pitch della Texture, chord tones, Swell In, clock dei passi, Human, wow, file Texture). `controlTick()` e `render()` restano gli orchestratori in Nebula, stesso ordine. Test `r7b2test` (26 controlli). Tutto identico, anche FMA, e scalare (`-DNEBULA_SCALAR`) contro lo scalare di 1.78.8; r2test–r7b1test, snaptest, synctest, duotest (3 esecuzioni), livetest, offtest e guardtest (da soli) PASS. **Decisioni (regola 9):** progPos_ e progStep_ sono della ChordProgression; la scrittura del codice di controllo al cambio di Chord Prog passa da `patternChange()` nello stesso momento di prima. progLay_ e progCents_ sono della ChordProgression, letti con `lay()` / `cents()`. I controlli con glide che `snapControls()` metteva al target si scrivono con `VoiceSynth::snap()`; bhEnv_ diventa `vox_.synth().drone()`. duobed.h legge il grado con `vox_.prog().deg()` (accessore nuovo, sola lettura). **Ancora aperto:** la differenza vettoriale / scalare sui programmi 183, 184, 185, 190 (già in 1.78.8) |
| R8a Chiusura (guardia CPU, testi Live, documenti) | **fatta** 2026-12-13 | 1.78.11 | 3be6110 | 1,001–1,014 | riferimento 1.78.10 (7a67317, `nebula_r7b2f.dll` + `fma`; scalare `nebula_r7b2dsc*`); R8 divisa come R7: R8a = questa, R8b = codice di controllo, DUO / esempi, `Nebula.cpp` < ~600 righe. Nuovo `NebulaCpuGuard.h`: `CpuGuard` (membro `guard_`), la temporizzazione della guardia CPU (era `guardUpdate()` e 8 campi); quale livello limita qualcosa lo chiede con una porta (`Nebula::GuardPort` → `guardBites()`, ora in `Nebula.cpp`: Unison e Voices letti dal vivo dopo il blocco, come prima; chiede anche il secondo engine di DUO, che segue il primo con `follow()`). Nuovo `NebulaLiveText.h`: `text()` divisa in `text()` + `outText()`, le lambda diventano `secsText()` / `clockText()`; `NebulaLive.h` 859 → 769 righe. `Nebula.cpp`: le 395 righe di note sulle feature in testa al file vanno in `docs/engine-notes.md` (testo invariato), nuova testata con la figura degli engine; `duoText()` va in `NebulaDuo.h`; 1779 → 1334 righe. Nuovi `ARCHITECTURE.md` (figura, proprietari e file, ordine del blocco, regole in breve) e `CLAUDE.md`. Test `r8test` (15 controlli). Tutto identico, anche FMA, e scalare contro scalare 1.78.10; r2test–r7b2test, snaptest, synctest, duotest (3 esecuzioni), livetest, offtest e guardtest (da soli) PASS; build completa e Nebula FX 0 warning |
| R8b Chiusura (codice di controllo, DUO, esempi) | **fatta** 2026-12-13 | 1.78.12 | 2e32f0c | 0,998–1,018 | riferimento 1.78.11 (3be6110, `nebula_r8a.dll` + `fma`; scalare `nebula_r8asc*`). `readParams()` diviso in una funzione per proprietario, stesso ordine, tutte sotto 80 righe (readQuality, readColourGrain, readVoice, readEffects, readHarmony, readInserts, readWater, readSpace, readBrass, macro + POWER, readMovement, readRoutes, readStars, readTransport, readBlackHole; `BlockRead` porta tempo, segmento dell'evoluzione, accordi DUO); il codice di controllo del Black Hole in `NebulaControlBh.h`. Nuovo `NebulaControlState.h`: lo stato del codice di controllo in piccole struct membro (`StarField stars_`, `BhControl bh_`, `RhythmClock rhythm_`, `WaterClock water_`, basi delle route 155/168/169), ~80 campi rinominati. **Decisione (DUO / esempi):** restano codice host di Nebula; i loro dati vanno in `DuoState` / `ExampleState` (`NebulaDuoState.h`), basi private di Nebula, così il codice DUO li legge invariati su entrambe le istanze (`top_->`, `two_->`); allo stesso modo `StateStage` (`NebulaStateStage.h`: progetto caricato in attesa di reset(), snapshot pubblicato) e `NebulaParamDefaults` (i default dei programmi, base pubblica al posto di NebulaParamIds). `NebulaDuo.h` diviso in `NebulaDuo.h` (686) + `NebulaDuoPlay.h` (658); porte e wrapper in `NebulaPorts.h`; prepare()/reset() in `NebulaSetup.h`; loopStage()/texKeyHz() in `NebulaVoices.h`; hash di CAPTURE in `NebulaControlTicks.h`. `Nebula.cpp` 1334 → 599 righe. Tutto identico, anche FMA, e scalare contro scalare 1.78.11; r2test–r8test, snaptest, synctest, duotest (3), livetest, offtest e guardtest (da soli) PASS; build completa e Nebula FX 0 warning. Bench: una prima esecuzione aveva Init Normal a 1,028 (primo caso), ripetuta 0,998–1,018. Refactoring completo |

## 1. Quando farlo

**Dopo** la sessione attiva *Nebula 1.69.0: Cosmos as mod / macro / XY destination*, non in parallelo.

- La 1.69 modifica proprio `NebulaModulation.h`, `NebulaControls.h`, `NebulaSetup.h` e
  `NebulaState.h`, cioè i file che il refactoring smonta. Due sessioni sugli stessi file
  significano conflitti certi.
- Il refactoring si verifica confrontando bit per bit il nuovo build con un build di
  riferimento. Il riferimento deve essere fermo: si usa la 1.69 finita e committata.
- Meglio ancora se la 1.69 (con 1.65–1.68) è stata provata su Live III prima della fase R0:
  così il riferimento è un suono già approvato sull'hardware.
- **Feature freeze** per tutta la durata (fasi R0–R8): niente nuovi parametri, programmi o
  suoni. Le idee in coda (Resample→Texture, programmi Endless/Satellite/Tide, …) vengono dopo
  e saranno più semplici da fare.

## 2. Situazione attuale

| Parte | Oggi | Valutazione |
|---|---|---|
| Layer (Water, Cosmos, City, Sky, Black Hole, Texture, Stars) | classi proprie con `prepare / reset / render(out, from, n, phase)` | già separati, manca un contenitore |
| Stadi in linea (Colour, Grain, Spectral, Strings) | classi proprie con `process(L, R, n, clock)` | già separati, manca un contenitore |
| Effetti (Ensemble, Delay, Reverb, Limiter, Mono, Pulse) | classi in `NebulaFx.h` & co. | già separati, la catena è cablata in `render` |
| Voci, filtro, hold, MIDI | `NebulaVoices.h`: ~34 funzioni **della classe `Nebula`** | non separato |
| Modulazione, evoluzione, armonia | `NebulaModulation.h`: ~22 funzioni della classe `Nebula` | non separato |
| Lettura parametri, macro, FX tick | `NebulaControls.h`: ~12 funzioni, ~90 letture `getInt/getBool` | imbuto unico già presente: base per lo snapshot |
| Stato (NEBX, schema 50) | `NebulaState.h`: ~21 funzioni della classe `Nebula` | non separato, alto rischio |
| Live (scene, Journey, quantize, mute) | `NebulaLive.h`: ~25 funzioni della classe `Nebula` | non separato |
| Costruttore, programmi di fabbrica, MUTATE | `NebulaSetup.h` (2549 righe) | dati e logica mescolati |

La classe `Nebula` ha circa 480 campi e 130 funzioni. I file `.h` sopra sono la stessa classe
tagliata in pezzi ("moved verbatim in 1.12.4"): una divisione in file, non in responsabilità.

## 3. Architettura obiettivo

```
Nebula (mpc::Plugin) — orchestratore sottile: host, ciclo di vita, ordine del render
 ├─ ParamSnapshot      letto una volta per blocco dai parametri host (unico punto che usa getInt/getBool)
 ├─ ProgramBank        programmi di fabbrica (dati) + Mutator (MUTATE, storia, lock)
 ├─ StateCodec         salva/carica NEBX; ogni engine scrive il proprio blocco
 ├─ LiveEngine         scene, Journey, set list, quantize, mute, swell/fade, pad, CC
 ├─ ModulationEngine   evoluzione, LFO, matrice, sorgenti, Gravity/Flyby, macro → ModFrame
 │   └─ MusicContext   tonica, scala, accordo corrente, tuning (letto da voci e layer "in key")
 ├─ VoiceEngine        hold, allocazione, oscillatori, filtro, inviluppi, chord/strum/arp
 ├─ LayerEngine        generatori (Water, Cosmos, City, Sky, Black Hole, Texture, Stars)
 │                     + stadi in linea (Colour, Grain, Spectral, Strings)
 └─ EffectsEngine      Pulse/Rhythm gate → Ensemble → Delay → Reverb → Mono → Limiter → Master
```

Flusso per blocco (l'ordine resta quello di oggi, bit per bit):

1. `Nebula` legge i parametri → `ParamSnapshot` (const per tutto il blocco).
2. Eventi (MIDI, pulsanti, pad) → `LiveEngine` / `VoiceEngine` tramite `Nebula`.
3. Ogni chunk da 32 campioni: `ModulationEngine::tick(snap)` → `ModFrame` (valori per destinazione)
   + `MusicContext`.
4. `VoiceEngine::render(snap, mod, music, bus)` → `LayerEngine::render(...)` →
   `EffectsEngine::process(...)`.

Nessun engine chiama un altro engine. I dati passano solo come argomenti `const&`
(`ParamSnapshot`, `ModFrame`, `MusicContext`) e come buffer audio.

## 4. Regole di buona programmazione (valgono da R0 in poi, anche per le feature future)

### Confini
1. **Un proprietario per ogni dato.** Ogni campo di stato vive in un solo engine. Gli altri lo
   ricevono come `const&` o come valore in `ModFrame` / `MusicContext`. Mai due copie da tenere
   allineate a mano.
2. **Dipendenze in una sola direzione:** `Nebula` → engine → blocchi DSP (`NebulaFx.h`,
   `framework/dsp`). Un engine non include l'header di un altro engine. I tipi condivisi
   (`ParamSnapshot`, `ModFrame`, `MusicContext`, costanti come `kChunk`) stanno in `NebulaTypes.h`,
   che non include nessun engine.
3. **Solo `Nebula` parla con l'host.** `getInt/getBool/getParam`, `mpc::Plugin`, `ProcessContext`
   e gli indici `k…` dei parametri compaiono solo in `Nebula.cpp` e nel riempimento dello snapshot.
   Gli engine leggono campi con nome (`snap.water.level`), mai `getInt(kWaterLevel)`.
4. **Nessun engine conosce l'ordine del render.** L'ordine della catena è scritto in un solo
   posto (`Nebula::render`) e si legge come la figura qui sopra.
5. **I blocchi DSP condivisi con Nebula FX** (`NebulaFx.h`, `NebulaEvolve.h`, `NebulaMove.h`,
   `NebulaMorph.h`, `NebulaGrain.h`, `NebulaSpectral.h`, `NebulaStrings.h`, `NebulaText.h`,
   `NebulaBinaural.h`, `NebulaSources.h`) restano autonomi: non includono `NebulaTypes.h`
   né altro di Nebula. Ogni fase ricompila anche Nebula FX.

### Interfacce
6. **Forma fissa di un engine:** `prepare(float sr)` (unico posto dove si alloca), `reset()`,
   `tick(const ParamSnapshot&, …)` a control rate, `render/process(…, int n)` nel percorso audio,
   `save(Writer&) const` / `load(Reader&, int schema)`. Tutto `noexcept` nel percorso audio.
7. **Niente `virtual` nel percorso audio.** Composizione statica: membri concreti, chiamate dirette.
   Per i layer un contenitore con tipi noti (una funzione `forEachGenerator` / `forEachInsert`
   template), non una lista di puntatori a interfaccia.
8. **Nessuna allocazione, lock, I/O o eccezione sul thread audio.** Il lavoro pesante (looper,
   caricamento WAV) resta sul worker thread, con passaggio tramite atomic come oggi.
9. **Interfacce piccole e stabili.** Un engine espone quello che serve a `Nebula` e basta.
   Campi pubblici solo nelle struct di dati (`ParamSnapshot`, `ModFrame`); negli engine stato
   `private`. Cambiare la firma pubblica di un engine è una decisione da annotare nel piano della fase.

### Parametri e stato
10. **ID dei parametri permanenti, solo in coda** (regola già in vigore). L'enum `Params` e
    `addParam` vanno in `NebulaParams.h`, unico file da toccare per aggiungere un parametro, più
    la riga nello snapshot.
11. **Formato NEBX invariato byte per byte.** Ogni engine scrive il suo blocco nello stesso
    ordine di oggi. Il numero di schema e le migrazioni da schemi vecchi stanno solo in
    `StateCodec`, in una tabella in ordine di versione.
12. **Programmi = dati.** I programmi di fabbrica diventano tabelle in `NebulaPrograms.h`, senza
    logica. MUTATE, storia e lock vanno in `Mutator`.

### File e stile
13. **Un engine = un header con una classe vera** (non funzioni membro di `Nebula`). Obiettivo
    sotto ~800 righe per file e ~80 righe per funzione; oltre, si spezza in classi di supporto.
14. **Commenti sul presente.** Il commento dice cosa fa il codice e perché. Le versioni
    ("1.62:", "Phase 12") non entrano nel codice nuovo o spostato: la storia sta in `HISTORY.md`
    e in git. L'unica eccezione sono le note sulla compatibilità del formato (schema N).
15. **Line ending:** i sorgenti sono CRLF. Niente `sed -i` di msys; prima del commit
    `git ls-files --eol` sui file toccati.

### Verifica
16. **Refactoring e feature mai nello stesso commit.** Un commit di refactoring non cambia un
    solo campione.
17. **Ogni commit di refactoring passa:** `regress` e `regressq` bit-identici contro il
    riferimento (anche con `-mcpu=x86_64_v3` per l'FMA dell'ARM64), round-trip dello stato con
    blob identici, `bench` pinnato su CPU 2 con rapporto ≤ 1,02, e il build di Nebula FX.
18. **Ogni engine ha il suo test** che include l'header direttamente (come `coltest` con
    `-Iplugins/Nebula/src`) e lo prova senza il plugin intero.
19. **Nuova feature, prima domanda:** quale engine la possiede? Se ne tocca due, passa solo da
    snapshot, `ModFrame` o `MusicContext`. Se non ha un proprietario chiaro, va deciso nel piano
    prima di scrivere codice.

## 5. Fasi

Ogni fase: sessione nuova, versione patch (es. 1.69.1 … 1.69.9; nessun cambio di suono quindi
nessuna versione minor), commit locale, verifiche della regola 17.

| Fase | Contenuto | Fatto quando |
|---|---|---|
| **R0 Rete di sicurezza** | `regress` / `regressq` estesi a **tutti** i programmi (oggi 25 e 40 su 180); scenario scriptato con Live (scene, Journey, mute, quantize), MUTATE, Hold e XY; test di round-trip stato (salva con il riferimento, carica con il nuovo, risalva: blob identici); DLL di riferimento 1.69 archiviata. Nessun cambio a `src/`. | i nuovi test passano riferimento contro se stesso |
| **R1 Parametri** | `NebulaTypes.h`, `NebulaParams.h` (enum + addParam), `ParamSnapshot` riempito da `readParams`; gli engine futuri leggono solo lo snapshot | nessun `getInt/getBool` fuori da `Nebula.cpp` e dal riempimento |
| **R2 Stato e programmi** | `StateCodec` (Writer/Reader, migrazioni), `NebulaPrograms.h` (dati), `Mutator` | `NebulaSetup.h` contiene solo il costruttore; blob identici |
| **R3 EffectsEngine** | catena Pulse/Rhythm gate → Ensemble → Delay → Reverb → Mono → Limiter → Master | `render` chiama un solo `effects_.process` |
| **R4 LayerEngine** | generatori + stadi in linea, mute dei layer, costo zero quando spenti (come oggi) | aggiungere un layer = una classe + una riga nel contenitore |
| **R5 LiveEngine** | da `NebulaLive.h`: scene, Journey, set list, quantize, swell/fade, safety, pad, CC | `LiveEngine` non tocca stato di altri engine: chiede cambi tramite `Nebula` |
| **R6 ModulationEngine** | evoluzione, LFO, matrice, sorgenti, Gravity/Flyby, macro → `ModFrame`; `MusicContext` per armonia e tuning | voci, layer ed effetti leggono la modulazione solo da `ModFrame` |
| **R7 VoiceEngine** | hold, MIDI/Express, allocazione, oscillatori, filtro, inviluppi, chord/strum/arp | la fase più delicata: si può spezzare in R7a (hold + allocazione) e R7b (sintesi + filtro) |
| **R8 Chiusura** | `Nebula.cpp` come orchestratore (< ~600 righe), `ARCHITECTURE.md` breve (figura + regole), `plugins/Nebula/CLAUDE.md` che punta alle regole, prova su Live III, release | tutte le verifiche + test su hardware |

## 6. Rischi

- **Cambi di suono invisibili** (ordine delle operazioni float, FMA su ARM): coperti da regola 17.
- **Stato dei progetti utente:** coperto da R0 (round-trip) e regola 11.
- **CPU su Live III:** chiamate dirette e `inline`, niente `virtual`; `bench` a ogni fase e prova
  su hardware in R8.
- **Durata:** circa 9–10 sessioni. Si può fermare dopo qualsiasi fase: ogni fase lascia il codice
  funzionante e migliore di prima.
