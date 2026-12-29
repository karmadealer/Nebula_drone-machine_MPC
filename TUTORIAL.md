# Nebula – tutorial veloce

Nebula è una **drone machine ambient**: tieni vivo un suono dentro il plugin, lo lasci evolvere
piano e puoi richiamare esattamente un momento che ti è piaciuto. Questa guida ti porta dal
primo suono a una performance in 10 minuti. I dettagli completi sono nel [manuale](docs/MANUAL.md) (in inglese).

## 0. Installazione (una volta sola)
1. Copia la cartella `KD - VST - Nebula` in una cartella **`VST2 Plugins`** su un drive dell'MPC.
2. Sull'MPC (MPC OS 3.10.1 o successivo): **Preferences → Enhancements (Beta)** → attiva
   **Enable Enhancements** ed **External Plugin Support**.
3. Su una traccia plugin scegli **External Plugins → KD → Nebula**.

## I primi 5 minuti sull'MPC Live III (1.48)
1. **Caricalo**: traccia plugin → **External Plugins → KD → Nebula**. Si apre sulla pagina **PERFORM**
   (tasto funzione 1; LIVE fino alla 1.78) con il preset **Start Here**: premi ancora il tasto 1 per **QUICK**.
2. **Fai un drone**: accendi **HOLD** (terza colonna), suona un pad grave e la sua quinta, togli le dita:
   il suono continua. Ripremi una nota tenuta per toglierla, una nuova la aggiunge (fino a 4). **RELEASE**
   sfuma tutto.
3. **Dagli carattere** con le prime due colonne di QUICK (ogni colonna è un gruppo di quattro Q-Link):
   i **Moods** (Drone = corpo, Space = riverbero, Dream = largo e fluttuante, Memory = nastro vecchio) e le
   **Macro**, pronte in ogni preset: **Macro 1** più brillante (Dark su un preset già brillante), **Macro 2**
   Shine (shimmer), **Macro 3** Layer (verso il secondo oscillatore) o Wide, **Macro 4** il modulo del preset
   (Water, Texture, Grain, Strings, Pulse, Strum, Vowel) oppure Echo. Il valore dice cosa fa: "Bright 40 %".
4. **Prova i preset** mentre il drone suona (scivola verso il nuovo suono). La lista va per famiglie: Start
   Here e i classici **NEB**, poi **DRM** (sognanti), **COS** (cosmici), **MEL** (malinconici), **FRZ**
   (glaciali), **ABY** (abissi), **MOV** (in movimento), **EXP** (da suonare con pressione e rotella), poi una
   famiglia per modulo, ognuna aperta dal suo **Init** (Start Here con acceso solo quel modulo).
5. **Tieni un momento**: Nebula evolve da solo. **CAPTURE** (quarta colonna) quando ti piace, **RECALL** per
   tornarci, **RE-EVOLVE** per un percorso nuovo (**Variation** = quanto si allontana). Registra con
   Resample o Bounce dell'MPC.

### Come è organizzato lo schermo (1.47)
Sei tasti funzione, un gruppo ciascuno, **al massimo quattro pagine per tasto**; ripremi lo stesso
tasto per la pagina successiva (dopo l'ultima si torna alla prima):

| Tasto | Gruppo | Pagine (pressioni 1 → 5) |
|---|---|---|
| 1 | PLAY | **PERFORM** (1.79, era LIVE: azioni, Macro, scene, SET AS BED e NEW CHORD, pad XY) / **QUICK** (Moods, Macro, HOLD e i pulsanti del momento) / **SOUNDS** (1.73: i preset per tipo di suono, Seamless) / **DUO** (1.77: il tuo drone sotto, il tuo solo sopra) / **HOR LOOP** (1.74: il buco nero e il looper insieme) |
| 2 | SOUND | ENGINE / TEXTURE / **FILTER** (filtri + inviluppo del volume) / **OSC MOD** (subarmoniche, Cross FM, LFO del filtro) |
| 3 | LAYERS | **HARMONY** (tonalità, accordi e progressioni) / STARS / **CLOUD** (Grain + Texture) / WATER / COSMOS |
| 4 | FX | FX / REVERB / **RESONATE** (Colour + corde simpatiche) |
| 5 | MOTION | EVOLVE / ORBIT / MUTATE (con Morph) / MOVE (con lo spazio 3D) / **JOURNEY** (1.60: il viaggio tra le scene, Quantize) |
| 6 | MOD | **MACROS** (1.60: da PLAY; Moods, Macro e la loro destinazione A, una riga per macro) / **MAC B-C** (1.83, prima sul tasto 4: destinazioni B e C delle macro) / LFO / MOD 1-4 / MOD 5-8 / **EXPRESS** (pressione, mod wheel e le sorgenti Chaos, Walk, Follow, Vox LFO) / **MIXER** (1.79: l'ultima pagina, le impostazioni: mute degli strati, Swell In, FADE OUT, Safety, mappe MIDI) |

Prima le pagine del suono, in fondo quella tecnica (MIXER). **Dove sono?** (1.79) In basso a destra ogni pagina dice
il tasto, il suo posto sul tasto e il suo posto tra tutte e 32: *PLAY 2/5 · 2/32* è QUICK.

**Dove sono finite le pagine della 1.46**: PERFORM è sparita (le 16 Q-Link del Program Mode sono le
stesse di prima); AMP è dentro FILTER; CHORDS dentro HARMONY; SOURCES dentro EXPRESS; MACRO AMT è
diventata MACROS (route A) + MAC B-C (route B e C); LOOPER è passata a PLAY (dalla 1.74 dentro HOR LOOP); RESONATE al
tasto 4, che ora si chiama **FX** (era SPACE). Osc1 Morph, Cutoff, Shimmer ed Evo Depth non sono più su
QUICK: stanno nelle loro pagine (ENGINE, FILTER, REVERB, EVOLVE) e restano sulle Q-Link del Program Mode.
Un controllo che compare su più pagine sta **sempre nella stessa cella**, quindi sulla stessa Q-Link
(Master e HOLD nello stesso punto su QUICK e HOR LOOP, CAPTURE su QUICK ed EVOLVE).

In alto a destra ogni pagina mostra il **flusso del segnale** (MOTION, poi VOICES → FILTER →
COLOUR → GRAIN → STRINGS → LAYERS → FX → REVERB → OUT) con accesi gli stadi su cui lavora la
pagina. HOLD, CAPTURE, RECALL, RE-EVOLVE e MUT BACK / FWD mostrano il loro **stato** in grande,
in bianco (1.83), accanto al nome (Held 2, Exact, Gen 14, 3 steps): si aggiorna quando tocchi il
controllo o cambi pagina.

### Cosa c'è di nuovo sullo schermo (1.30)
- **Archi colorati**: l'arco di ogni manopola (e il riempimento dei fader) ha il colore di famiglia
  del controllo (vedi sotto): arancio timbro, azzurro spazio, verde movimento, rosa livelli, oro note.
- **Icone** sui pulsanti che agiscono a ogni pressione: CAPTURE ◉, RECALL ↺, RE-EVOLVE ⟲,
  RELEASE ■, MUT BACK |◀, MUT FWD ▶|, MUTATE ✦, FLYBY (una cometa).
- **Nomi dentro i riquadri**: nei selettori (Hold Mode Normal / Latch / Drone / Layer, HOLD Off /
  Armed, le forme d'onda...) il nome di ogni scelta è dentro il suo riquadro; quello scelto è acceso.
- **Valori con unità e nomi**: "40 %", "+4 ct", "-35 %"; Osc1 Morph dice le forme d'onda ("Saw",
  "Saw>Sqr 40%"), i Pan "L 40 / C / R 40", Dream e Memory "Off" a 0, Randomness "Periodic" e
  "Random" agli estremi, le ampiezze stereo "Mono" a 0.
- **Controlli attenuati**: quando un modulo è spento (WATER Off, CONSTELL Off, Grain / Tex / Str
  Mix a 0, Pulse o Strum a 0, uno slot MOD con Src Off...) i suoi controlli sono grigi. Funzionano
  lo stesso: puoi prepararli prima di accendere il modulo.
- **Un colore per gruppo**: lo sfondo di ogni pagina prende il colore del suo tasto (PLAY rosa,
  SOUND arancio, LAYERS oro, FX azzurro, MOTION verde, MOD viola) e il sottotitolo dice il
  gruppo ("SOUND · ENGINE").
- **Alone dorato (1.47)**: quando un modulo è spento, il suo interruttore (WATER, CONSTELL, Grain Mix,
  Pulse, Strum, Cross FM, Flt2 Mode, Shimmer, Drone Voices, Chord Prog, Loop, Binaural…) ha un bordo
  dorato e il valore *Off* in oro: "questo modulo è spento, accendilo qui". Una Macro senza
  destinazione A appare grigia (in quel programma non muove ancora nulla).

### Come leggere lo schermo (1.21)
- **Colore di famiglia**: la barretta colorata accanto al nome dice che tipo di controllo è.
  **Oro** = tonalità e note (Root, Scale, Tuning, Planet, accordi, ottave); **azzurro** = spazio
  (Space, Dream, riverbero, Freeze, delay, ampiezza stereo); **verde menta** = movimento ed
  evoluzione (Evo, Orbit, CAPTURE / RECALL, MUTATE, LFO, MOD, Drift, Wow, Morph); **rosa** = livelli
  (Master, ogni Mix e Level, inviluppo, HOLD / RELEASE / Hold Mode); **arancio** = filtro e timbro
  (Cutoff, Resonance, Air, Tape Drive, forme d'onda, Colour, carattere di Grain / corde / texture,
  Quality).
- **Segno di collegamento** (due anelli in alto a destra del controllo): quel parametro compare su
  più pagine ed è **lo stesso valore**, non una copia. Stability su HARMONY e su EVOLVE è la
  stessa manopola: se la giri su una pagina, cambia anche sull'altra. Lo stesso vale per Moods e
  Macro (QUICK e MACROS), Master e HOLD (QUICK e HOR LOOP), Variation, CAPTURE, RECALL, RE-EVOLVE
  (QUICK, EVOLVE): sempre nella stessa cella.
- **Valori parlanti**: alcuni switch dicono cosa fanno. Per esempio Hold Mode "Latch: holds"
  (tiene l'accordo), Freeze "On: frozen" (riverbero congelato), Evo Freeze "On: paused"
  (evoluzione ferma), i Sync "On: tempo" (segue il tempo dell'MPC) o "Off: free" (velocità
  libera). I tempi hanno l'unità: "450 ms", "2.5 s", "2.2 kHz", "-6.0 dB"; dalla 1.30 anche le
  percentuali e i cent ("40 %", "+4 ct").
- **Valori che descrivono il suono (1.50)**: le manopole continue dicono con una parola cosa
  succede al suono, con il numero accanto: Cutoff "Warm 2.2 kHz" (da "Dull" ad "Airy"), Rev Size
  "Hall 45 %" (Room, Hall, Church, Cosmos), Drift "Seasick 80 %", Grain Size "Dust" / "Grains" /
  "Smear", gli LFO "Still" (più lenti di un minuto) / "Slow" / "Wave" / "Pulse" / "Flutter". Drone e
  Space a metà dicono "As set": il preset così com'è. E ogni colonna dice a cosa serve
  ("CROSS FM · VOICES RING", "MOMENT · SAVE & RETURN"). Tabella completa nel [manuale](docs/MANUAL.md#how-the-screen-talks).

## 1. Il primo drone (2 minuti)
1. Vai alla pagina **QUICK** (tasto funzione 1 premuto due volte). Il preset *Start Here* (fino alla 1.47 *Init Nebula*) è già aperto e "sognante".
2. Accendi **HOLD** (terza colonna). La modalità predefinita è **Drone**; accanto al nome leggi
   *Armed*, poi *Held n* con il numero di note tenute.
3. Suona 2–3 pad (per esempio una nota grave e la sua quinta), poi **togli le dita**: il suono
   continua da solo.
4. Suona di nuovo una nota tenuta per **toglierla** dal drone; una nuova nota si **aggiunge**
   (massimo 4).
5. Premi **RELEASE** per far sfumare tutto (durata = *Hold Fade*). HOLD resta armato: le note
   successive vengono di nuovo tenute.

> RELEASE, CAPTURE, RECALL, RE-EVOLVE e FLYBY agiscono **a ogni pressione**: ignora se appaiono
> accesi o spenti.

### Le quattro modalità di Hold (Hold Mode)
| Modalità | Uso tipico |
|---|---|
| **Normal** | HOLD come pedale sustain; lo stop del transport rilascia tutto |
| **Latch** | Tiene l'ultimo accordo; un accordo nuovo lo sostituisce con una dissolvenza |
| **Drone** | Costruisci il drone nota per nota (aggiungi/togli) |
| **Layer** | Il primo accordo diventa il drone; poi suoni melodie libere sopra |

In Latch, Drone e Layer il drone **sopravvive allo stop del transport**, al cambio preset e alla
riapertura del progetto.

## 2. Dare carattere: la pagina QUICK
La prima colonna (MOODS) sono le quattro macro fisse di Nebula, che funzionano in ogni preset; la
seconda (MACROS) le **Macro 1–4** del preset (dalla 1.48 pronte in ogni preset, vedi 6q). La forma d'onda
(**Osc1 Morph**, pagina ENGINE), la luminosità (**Cutoff**, FILTER), lo **Shimmer** (REVERB) e quanto si
muove da solo (**Evo Depth**, EVOLVE) sono nelle loro pagine e sulle Q-Link del Program Mode. I Moods:
- **Drone**: più corpo (sub, accordi, rumore) e code più lunghe. 50 % = come da preset.
- **Space**: più riverbero e delay, più largo. 50 % = come da preset.
- **Dream**: aperto, largo, fluttuante (chorus, riverbero grande, aria).
- **Memory**: scuro e consumato, come un nastro vecchio (saturazione, wow, fruscio leggero).
- Dream e Memory alti insieme = un ricordo lontano e sognante.
- **Freeze** (pagina REVERB) congela la coda del riverbero: suona sopra una "nuvola" ferma.

Prova anche i preset (dalla 1.48 in ordine di famiglia, **Start Here** per primo): **NEB** (i classici),
**DRM** (sognanti), **COS** (cosmici), **MEL** (malinconici), **FRZ** (glaciali), **ABY** (abissi scuri),
**MOV** (in movimento), **EXP** (pressione e rotella), poi una famiglia per modulo con il suo **Init**
(SHM, COL, GRN, SYM, TEX, WTR, STR stelle, ARP, PLS, SUB, SBH, FLT, XFM, ENV, MAC, PRG, LOOP, e dalla 1.54 **BHL**, il buco nero). Cambiare preset mentre tieni un
drone **non lo interrompe**: il suono scivola verso quello nuovo.

In fondo alla lista: **TOUR** (visite guidate), **DST** (grandi ottoni), **SKY** e, dalla 1.78, **NOR**: le scene
notturne di una colonna sonora noir di fantascienza anni '80. Ottoni nella pioggia di una città di notte (*Wet
Asphalt*, *Rooftop Vigil*), pad che **scendono di intonazione mentre si spengono** (*Slow Descent*, *Last Ember*:
tieni un accordo qualche secondo e lascialo), campane di vetro (*Glass Chimes*, *Far Bells*), un sax sintetico col
fiato (*Alley Sax*: suona una melodia lenta e fai oscillare il dito sul pad, la pressione lo fa vibrare), un piano
elettrico (*Night Keys*) e bassi scuri che pulsano a tempo (*Undercity*, *Night Engine*). In tutti e dieci **Macro 4
Fall** fa sprofondare tutto il suono, e il pad XY in alto fa lo stesso.

## 3. Lasciarlo evolvere (pagina EVOLVE, tasto 5)
- **Evo Depth**: quanto si muove il suono (0 = fermo). **Evo Speed**: quanto in fretta.
- **Randomness**: 0 = orbita regolare che si ripete, 100 = percorso casuale (ma sempre morbido).
- **Stability**: più è alta, più l'evoluzione resta consonante e tranquilla.
- **Evo Freeze**: ferma l'evoluzione dove si trova (il suono continua a vivere).

### Fotografare un momento
1. Quando il suono ti piace, premi **CAPTURE** (il valore mostra *Exact*).
2. Continua a suonare e lascia che il suono cambi.
3. Premi **RECALL**: in ~1,5 s torna esattamente a quel momento e riparte da lì.
4. **RE-EVOLVE** crea una nuova variante dello stesso preset (*Gen n*); **Variation** decide quanto
   si allontana dall'originale.

CAPTURE, RECALL, RE-EVOLVE e Variation sono anche su QUICK, nella stessa cella (colonna MOMENT).
Il momento catturato si salva con il progetto. **Orbit** (pagina ORBIT, con il transport in play) lega
l'evoluzione alla posizione del brano: la stessa battuta dà sempre lo stesso suono.

### Evoluzione a tempo (pagina ORBIT, tasto 5 premuto due volte; 1.13)
- **Orbit Sync** *On*: ogni segmento dell'evoluzione dura **Orbit Div** battute (1–16) al tempo
  dell'MPC, invece di seguire Evo Speed (pagina EVOLVE). Funziona sia in play sia
  a sequencer fermo.
- Con **Orbit** acceso insieme, l'orbita contiene un numero intero di segmenti: Orbit Len 16 e
  Orbit Div 4 = un nuovo segmento ogni 4 battute del brano.

## 4. Armonia (pagina HARMONY, tasto 3)
- **Drone Voices** aggiunge note d'accordo a ogni nota suonata (quinta, ottava, sus, minore, maj7…).
- **Root** + **Scale** tengono gli accordi nella tonalità. Le note che suoni tu non vengono mai cambiate.
- **Harm Drift** fa cambiare l'accordo lentamente da solo, sempre dentro la scala.
- **Tuning**: *Equal* (normale), *Just* (intervalli puri, più "fermi"), *Cosmic* (tonica accordata
  su un pianeta: scegli **Planet**).

Ricetta: Drone Voices *Sus2*, Root *A*, Scale *Dorian*, Tuning *Just*, Harm Drift 30 %.

## 5. Movimento (pagina MOVE, tasto 5; pagine LFO / MOD, tasto 6)
- **Gravity**: tre "pianeti" lentissimi muovono filtro, panorama e riverbero. Alza Gravity e
  regola **Grav Period** (più lungo = più lento).
- **FLYBY**: il drone ti passa accanto come una cometa (effetto Doppler, panorama e onda di
  riverbero). Si attiva con il tasto o, con *Fly Source = Note*, con un pad (di default C1, nota 36),
  così puoi metterlo in sequenza.
- **LFO 1–4** e **MOD 1–8**: la modulazione, spiegata qui sotto.
- **LFOn Sync** (1.13, pagina LFO): *On* = l'LFO va a tempo, un ciclo ogni **LFOn Div** (da 1/16
  a 16/1, anche puntati *D* e terzine *T*; 4/1 = 4 battute). Con il sequencer in play l'LFO segue
  la posizione del brano (stessa battuta = stesso valore); da fermo continua al tempo da dove si
  trova. *Off* = Rate in Hz, come prima. Cambiare preset rimette tutti i Sync su Off.

Ricetta: LFO 1 *Sine*, Sync *On*, Div *2/1*; MOD 1: *LFO 1* → *Cutoff*, Depth 30 %: il filtro
respira ogni due battute.

### La modulazione in parole semplici (1.76)
Modulare vuol dire **avere una mano che gira una manopola per te**. Lo schermo fa sempre le stesse tre domande:
- **WHO MOVES** (Src): di chi è la mano? Un LFO (va avanti e indietro da solo), un pianeta, il tuo dito sul pad XY.
- **WHAT MOVES** (Dest): quale manopola gira? Volume, Cutoff, Pitch, Pan…
- **HOW MUCH** (Depth o Amt): quanto la gira? 10 % appena, 100 % tutta; sotto zero = al contrario.

Una colonna di MOD 1-4 è un movimento. Quanto va veloce lo decidi sulla pagina LFO.

**Comincia dagli esempi**: tieni un accordo e, in basso su **MOD 1-4** (tasto 6 premuto tre volte), tocca **Breath**,
**Wave**, **Sway**, **Drift**, **Tremolo**, **Vibrato**, **Flicker** o **Pulse**. L'etichetta dorata mostra la colonna
che ha riempito: guarda com'è fatta e cambiala. **OFF** rimette tutto com'era; **KEEP** lo tiene nel suono.
Gli esempi non toccano mai quello che il suono sta usando, né MOD 7 e 8 (il pad XY). Con DUO muovono il suono che stai modificando (EDIT).
Cambiando preset o scena l'esempio se ne va: se ti piace, premi prima KEEP.

**Tre movimenti da fare a mano** (preset *Start Here*, tieni un accordo)
1. **Il suono respira** (la mano è un LFO). Pagina LFO: LFO 4 *Sine*, Rate circa 0,14 Hz (7 s). MOD 1-4, una colonna con
   Src Off: Src *LFO 4*, Dest *Volume*, Depth 50 %. Poi cambia Dest in *Cutoff*: stessa mano, altra manopola.
2. **Premi più forte e si apre** (la mano è il tuo dito). Pagina EXPRESS: Press Dest 1 *Cutoff*, Press Amt 1 +40 %.
   Premi il pad dopo che la nota è partita.
3. **Una manopola, due cose** (la mano è una Macro). MACROS: Mac1 Dest A *Cutoff*, Amt A +60 %. MAC B-C (tasto 6, seconda pagina): Mac1
   Dest B *Volume*, Amt B −40 %. Gira la Macro 1: il suono si schiarisce e intanto fa un passo indietro.

## 6. Constellation: le "stelle" (pagina STARS, tasto 3 premuto due volte)
Una voce interna che suona note lente e sparse nella tonalità del drone, come stelle che si
accendono sopra il suono.
1. Tieni un drone (HOLD), poi accendi **CONSTELL** e alza **Star Level**.
2. **Star Density**: quante stelle (0 % nessuna, 100 % una a ogni passo).
3. **Star Sync**: *Sync* = un passo ogni **Star Div** del tempo dell'MPC; *Free* = un passo ogni
   **Star Rate** secondi.
4. **Star Notes**: *Scale* = qualsiasi nota di Root + Scale; *Chord* = solo le note del drone.
   **Star Range** e **Star Oct** decidono quanto in alto suonano.
5. **Star Tone**: 0 % = pluck morbido (per suoni scuri), 100 % = campana di vetro.
   **Star Length** = quanto risuona ogni stella; **Star Width** = quanto si spargono nel panorama.

Le stelle suonano solo mentre il drone ha almeno una nota e non restano mai appese: con
RELEASE, stop o cambio preset smettono di nascerne di nuove e quelle che suonano sfumano da sole.
Sono deterministiche: CAPTURE/RECALL riportano anche le stesse stelle, RE-EVOLVE dà un cielo
nuovo. Preset da provare: **STR Constellation**, **STR Distant Lights**, **STR Night Bells**.

## 6b. Suonarlo con le dita (pagina EXPRESS, tasto 6 premuto cinque volte)
Nei preset di fabbrica, premendo più forte un pad il suono si apre (più filtro e più riverbero);
la mod wheel (CC 1) aggiunge shimmer e ampiezza stereo.
1. **Press Dest 1/2** e **Press Amt 1/2**: dove va la pressione e quanto (anche in negativo).
2. **Wheel Dest 1/2** e **Wheel Amt 1/2**: lo stesso per la mod wheel.
3. **Press Glide**: corto = risposta immediata; lungo (1–3 s) = il drone "respira" dietro le dita.
4. **Press Curve**: *Soft* per un tocco leggero, *Hard* se vuoi che risponda solo premendo forte.

Se la pressione non fa nulla, controlla che l'MPC mandi l'aftertouch dei pad alla traccia.
La pressione è un gesto dal vivo: non entra in CAPTURE/RECALL.

## 6c. Un riverbero più "lush" (pagina REVERB, tasto 4 premuto due volte)
**Rev Mode** sceglie il riverbero: *Classic* è quello di sempre (i preset di fabbrica e i
progetti vecchi suonano identici); *Lush* è più morbido e arioso: la coda si muove piano, è più
densa e lo shimmer non ha il ronzio "metallico".
1. Metti **Rev Mode** su *Lush*, alza **Shimmer** (40–70 %) e **Rev Size**.
2. **Shim Intvl** (compare solo in Lush): *+12* ottava sopra, *+7* quinta, *+19* ottava + quinta
   (molto celeste), *−12* ottava sotto (scuro, cinematografico).
3. Il passaggio Classic ↔ Lush sfuma in circa 0,1 s: puoi cambiarlo anche mentre suona.
Freeze funziona uguale: blocca la coda Lush finché non lo spegni.

## 6d. Qualità e CPU (pagina TEXTURE, tasto 2 premuto due volte)
**Quality** decide quanto lavora il processore:
- *Normal* (predefinito): il suono di sempre, identico alla versione 1.8.
- *Eco*: al massimo 3 voci di unison per oscillatore e riverbero Classic anche se Rev Mode è
  Lush. Il suono è un po' più asciutto, ma nel caso più pesante usa circa il 37 % di CPU in meno.
  Usalo se l'MPC fatica o se vuoi più istanze di Nebula.
- *High*: la saturazione a nastro (Tape Drive) lavora a frequenza doppia, così i suoni brillanti
  con Drive alto non hanno "sporcizia" digitale (aliasing). Costa circa il 6–20 % in più.
Puoi cambiarlo mentre suona (sfuma senza click). Cambiare preset non cambia Quality: resta
quello che hai scelto per quella traccia. I progetti vecchi si aprono in Normal.
Dalla 1.20.1 Nebula usa circa l'11–14 % di CPU in meno in tutte e tre le modalità, con lo stesso
identico suono (anche i progetti salvati suonano uguali). La 1.49 alleggerisce ancora, sempre con lo
stesso suono: i filtri BP / HP / Notch, il filtro 2 e il Flt FM, la modalità High (circa metà del
costo in più di prima) e le voci Blend / Reverse dello shimmer.

**CPU Guard** (1.49, stessa pagina, in alto a destra) è una protezione contro i sovraccarichi:
scegli una soglia, cioè quanta parte del tempo del blocco audio questa istanza può usare
(*60 %*, *40 %* o *25 %*). Se Nebula la supera per mezzo secondo, si alleggerisce di un passo:
unisono 5, poi 3, poi unisono 2 e al massimo 6 voci per le note nuove, infine unisono 1 e 4 voci
(le note che suonano già continuano). Ogni passo sfuma come il cambio a Eco, senza click. Quando
il carico resta sotto metà della soglia per qualche secondo, torna indietro di un passo alla
volta. Il valore dice la soglia ("40 %: thins"); *Off* (predefinito) non interviene mai e il suono
è quello di sempre. Non cambia con i preset e non viene salvato lo stato di alleggerimento: un
progetto si riapre sempre pieno.

## 6e. Colore: vocali e risonanze (pagina RESONATE, tasto 4 premuto tre volte, prime due colonne)
Due effetti di timbro prima del nastro, spenti finché non alzi il loro Mix:
- **Formant Mix** fa "cantare" il drone come un coro: **Vowel** sceglie la vocale (A, E, I, O,
  U; in mezzo leggi per esempio "A-E 40"), **Vowel Move** la fa scivolare piano da sola seguendo
  l'evoluzione (Evo Freeze la ferma, CAPTURE/RECALL la ritrovano), **Fmt Shift** rende la "gola"
  più piccola (+) o più grande (−).
- **Reso Mix** aggiunge risonatori accordati sulle note che suonano (anche gli accordi di
  Drone Voices e l'accordatura Just/Cosmic): il drone vibra come corde simpatiche o vetro.
  **Reso Decay** è quanto suonano dopo (fino a 12 s), **Reso Bright** da scuro a cristallino.
Prova i preset **COL Cosmic Choir** (coro di vocali), **COL Glass Resonance** (vetro) e
**COL Vowel Dusk** (scuro, "O–U"). In *Eco* il colore costa ancora meno (2 formanti, 4
risonatori). Cambiare preset imposta il colore del preset (quelli vecchi lo spengono); i
progetti vecchi si aprono con il colore spento.

## 6f. MUTATE: una variazione a ogni pressione (pagina MUTATE, tasto 5 premuto tre volte, prima colonna)
RE-EVOLVE cambia il *percorso* dell'evoluzione; **MUTATE** cambia il *suono*: a ogni pressione
forme d'onda, filtro, effetti, accordi aperti di Drone Voices, LFO e slot di modulazione e il
Colore si spostano verso una nuova variante, sempre dentro limiti sicuri (volume simile, nessun
click: tutto scivola come un cambio di preset).
- **Mutate Amt**: quanto lontano va (0 = niente, 40 % = variazione gentile, 100 % = suono nuovo).
  Con valori bassi puoi premere più volte e "spostarti" piano piano.
- **Mutate Harm**: se acceso cambia anche tonalità, scala, accordatura (Equal/Just) e accordi.
  Spento, l'armonia resta la tua.
- Non tocca mai Master, HOLD, i tempi dell'inviluppo (Attack / Release), Unison/Voices/Quality (CPU),
  Rev Mode, le macro, le stelle e i comandi Express.
- Dalla 1.55 muove anche Cross FM, le subarmoniche (livelli e divisioni), il tipo di filtro (tra BP / HP /
  Notch), il filtro 2, Flt FM, Shim Blend e Shim Mode, ma **solo se il tuo suono li usa già** (non accende
  mai un modulo), e la forma dell'inviluppo (Atk / Rel Curve; Decay e Sustain se Sustain è sotto il 100 %).
  I lock li coprono: Lock Osc (Cross FM, subarmoniche), Lock Filter (filtri, Flt FM), Lock FX (Shim Blend /
  Mode), Lock Mod (forma dell'inviluppo).
- Non è un "annulla": se ti piaceva di più prima, ricarica il preset o salva prima il progetto.
  In compenso è ripetibile: dopo aver riaperto un progetto, le stesse pressioni danno gli stessi
  suoni.

### I nuovi preset (1.11)
Dodici preset in più (28–39): **COS Lush Horizon**, **DRM Velvet Sky**, **MEL Rainy Window**,
**ABY Sunken Choir**, **FRZ Glacier Hymn**, **MOV Drifting Moons**, **STR Lush Starfield**,
**COL Singing Bowls** e la nuova famiglia **EXP** (Express), da suonare premendo forte sui pad e
con la rotella: **EXP Breath Pad** (si apre e "respira" con la pressione), **EXP Swell Choir**
(coro che si gonfia), **EXP Wind Organ** (organo d'aria: solo una pressione decisa lo apre),
**EXP Pressure Glow** (la pressione accende lo shimmer). Tutti hanno lo stesso volume di Init.

## 6g. Morph: scivolare verso un altro preset (pagina MUTATE, tasto 5 premuto tre volte, quarta colonna; 1.14)
Il Morph porta il tuo suono, un po' alla volta, verso un preset di fabbrica, senza cambiare preset.
1. Premi il tasto funzione 5 tre volte (EVOLVE → ORBIT → **MUTATE**): Morph è nella colonna MORPH.
2. **Morph Target** (Q-Link 12, menu): scegli il preset di arrivo, per esempio *ABY Sunken Choir*.
3. Gira **Morph** (Q-Link 16): 0 % = il tuo suono, 100 % = il preset scelto. A metà strada hai un
   ibrido dei due: filtro, inviluppi, effetti, mood, colore, livelli scivolano insieme.
4. Le manopole continuano a mostrare **il tuo** suono (A): puoi modificarlo anche mentre il Morph
   è a metà. Il Morph non scrive nessun parametro.
- Restano sempre i tuoi (non si "morphano"): forme d'onda, ottave e semitoni, Unison, Voices,
  HOLD e Hold Mode, accordi / tonalità / scala / accordatura, Freeze, Orbit, forme degli LFO e
  sorgenti / destinazioni della matrice, interruttori delle stelle, Rev Mode, Quality. Una
  profondità della matrice o di Express si muove verso quella del preset solo se la rotta
  (sorgente e destinazione) è la stessa; altrimenti si spegne piano piano.
- Niente click: il Morph scivola (da 0 a 100 % in mezzo secondo) anche se giri il Q-Link di
  colpo, e cambiare Morph Target mentre sei a metà fa una dissolvenza di mezzo secondo.
- Cambiare preset tiene Morph e Morph Target (cambia solo il punto di partenza A). Morph e
  Morph Target si salvano col progetto; i progetti vecchi si riaprono con Morph a 0.
- Il Morph non è nei 16 Q-Link della modalità Program (quelli restano come prima).
- Idea: automatizza **Morph** nel sequencer per far "viaggiare" il drone da un preset all'altro
  in 16 o 32 battute.

## 6h. Grain: una nuvola di granelli del drone (pagina CLOUD, tasto 3 premuto tre volte, prime due colonne; 1.15)
Il Grain registra il drone stesso (gli ultimi ~3 secondi) e lo risuona a pezzettini brevi,
"granelli", sparsi nello stereo: una nuvola che respira sopra il suono. È spento finché non alzi
**Grain Mix**.
1. Premi il tasto funzione 3 tre volte (HARMONY → STARS → **CLOUD**).
2. Suona un accordo (o tienilo con HOLD) e alza **Grain Mix** (Q-Link in basso a sinistra):
   50 % = drone + nuvola, 100 % = solo la nuvola.
3. Colonna **GRAIN CLOUD**: **Grain Size** (20–500 ms: corti = polvere luccicante, lunghi = onde lente),
   **Grain Dens** (granelli al secondo, 1–40), **Grain Spray** (quanto indietro nel tempo
   pescano: alto = nuvola sfocata, senza tempo).
4. Colonna **PLAY**: **Grain Pitch** (0, +12, +7, −12 semitoni oppure **Random**, uno di questi a
   caso per ogni granello), **Reverse** (quanti granelli suonano al contrario), **Grain Spread**
   (quanto si allargano nello stereo), **Grain Freeze**.
- **Grain Freeze** smette di registrare: la nuvola continua a suonare quello che ha in memoria,
  anche dopo che hai lasciato le note. Spegnilo e torna a seguire il drone, senza click. È diverso
  dal **Freeze** del riverbero (che tiene la coda): puoi usarli insieme. Tiene solo ciò che è
  stato registrato con Grain acceso (accendendo Grain la memoria riparte vuota).
- I granelli passano poi per nastro, ensemble, delay e riverbero, come il resto del drone.
- Prova i preset **GRN Stardust Cloud** (pad morbido con nuvola larga), **GRN Octave Halo** (alone
  un'ottava sopra), **GRN Reverse Tides** (granelli lunghi al contrario, un'ottava sotto) e
  **GRN Glitter Rain** (pioggia fitta di granelli a intonazione casuale).
- Cambiare preset imposta il Grain del preset (quelli vecchi lo spengono); i progetti vecchi si
  aprono con il Grain spento. Il Morph fa scivolare Mix, Size, Dens, Spray, Spread e Reverse;
  Grain Pitch e Grain Freeze restano i tuoi. MUTATE non tocca il Grain.
- CPU: anche al massimo (Size 500 ms, Dens 40) il Grain aggiunge circa un decimo al preset più
  pesante; in *Eco* al massimo 12 granelli insieme, in *Normal* 32, in *High* 48.

## 6i. Spectral Freeze: un congelamento senza battimenti (pagina REVERB, tasto 4 premuto due volte; 1.16)
Il **Freeze** classico tiene il riverbero "in loop": a volte il livello sale e scende piano di un
dB o due (un battimento lento, si sente bene su *ABY Sunken Choir*). Con **Freeze Mode** puoi
scegliere un altro modo di congelare.
1. Premi il tasto funzione 4 due volte (FX → **REVERB**). **Freeze Mode** è nella seconda colonna,
   in basso (sotto Freeze e Shim Intvl).
2. Mettilo su **Spectral**, suona un accordo con **Rev Mix** alto e premi **Freeze**.
3. Nebula fa una "fotografia" del suono del riverbero (il suo spettro, in circa 0,4 s) e la fa
   suonare all'infinito con fasi che derivano piano a caso: un pad fermo, liscio e arioso, senza
   loop, senza battimenti e senza calo di volume. Entra sfumando in circa mezzo secondo, poco dopo
   la pressione (il tempo di "ascoltare").
4. Mentre è congelato puoi suonare sopra: le note nuove si sentono asciutte (e alimentano il
   riverbero vivo, nascosto).
5. Spegni **Freeze**: il riverbero vivo torna in 0,6 s e lo strato congelato si spegne come una
   coda di riverbero (più è grande **Rev Size**, più dura). Se riaccendi Freeze mentre la coda
   suona ancora, Nebula fa una nuova fotografia e ci scivola sopra senza click.
- *Classic* (predefinito) è il Freeze di sempre: preset e progetti vecchi suonano identici e si
  aprono in Classic. Freeze Mode non cambia con i preset (come Quality) e il Morph non lo tocca.
- CPU: con Spectral congelato circa +5 % sul preset più pesante (in *Eco* la FFT è più piccola);
  quando non è congelato non costa nulla.

## 6j. Corde simpatiche: le corde che suonano da sole (pagina RESONATE, tasto 4 premuto tre volte, ultime due colonne; 1.18)
Come nel sitar o nella viola d'amore: un banco di corde accordate sulla **tonalità** che nessuno
pizzica. È il drone a farle vibrare: una corda suona solo se nel drone c'è la sua nota (o una sua
armonica), si gonfia piano mentre tieni l'accordo e continua a risuonare dopo. È spento finché
non alzi **Str Mix**.
1. Premi il tasto funzione 4 tre volte (FX → REVERB → **RESONATE**).
2. Suona un accordo (o tienilo con HOLD) e alza **Str Mix** (fader in fondo alla terza colonna): le corde
   si aggiungono sopra il suono asciutto (100 % ≈ +1 dB con i valori predefiniti).
3. Colonna **STRINGS**: **Str Range** (1, 2 o 3 ottave di corde dal Do3 in su, partendo dalla
   tonica), **Str Decay** (quanto suonano, 1–30 s), **Str Bright** (scuro = resta solo la
   fondamentale, brillante = corde metalliche e luccicanti).
4. Colonna **SPACE**: **Str Spread** (quanto il banco si apre nello stereo: corde gravi a sinistra,
   acute a destra) e **Str Detune** (una piccola stonatura fissa per corda, fino a ±12 cent:
   battimenti lenti contro il drone).
5. La tonalità si sceglie sulla pagina **HARMONY** (tasto 3): **Root**, **Scale** e **Tuning** (e
   **Planet** in *Cosmic*); le corde la seguono. Con *Free* le corde sono tonica, seconda,
   quarta e quinta. Cambiando tonalità le corde si riaccordano sfumando, senza glissati.
- Corde: *Eco* 6, *Normal* 12, *High* 16. Se la scala ha più note, vincono le più consonanti
  (toniche, quinte, quarte…).
- Differenza dal **Reso** (seconda colonna di RESONATE): il Reso sono 6 risonatori in un'ottava che seguono
  le note che **suoni**; le corde stanno ferme sulla **scala**, su più ottave, risuonano anche su
  note che nessuno suona (nel test un terzo dell'energia è su note non suonate), durano di più
  (fino a 30 s) e sono larghe nello stereo. Puoi usarli insieme.
- Prova i preset **SYM Taraf Dawn** (Re frigio, corde brillanti un po' stonate), **SYM Glass Harp**
  (Sol lidio, tre ottave di corde di vetro, Lush) e **SYM Dusk Strings** (La minore pentatonico,
  corde scure e lunghe, Memory).
- Cambiare preset imposta le corde del preset (quelli vecchi le spengono); i progetti vecchi si
  aprono con le corde spente. Il Morph fa scivolare Mix, Decay, Bright, Spread e Detune; Str Range
  resta il tuo. MUTATE non tocca le corde. Attenzione: un'automazione di **Morph Target**
  registrata con la 1.16 può puntare a un preset vicino (la lista ora ha 47 preset); i progetti
  salvati sono a posto.
- CPU: al massimo (3 ottave, Decay 30 s) circa +12 % sul preset più pesante in *Normal*; a Str
  Mix 0 non costa nulla.

## 6k. Far muovere Grain e corde (pagine MOD e EXPRESS; 1.19)
Dalla 1.19 la matrice di modulazione e le route Express possono muovere anche il Grain e le corde.
In fondo a ogni menu **Dest** (Mod1–8 Dest, Press Dest 1/2, Wheel Dest 1/2) ci sono sette voci nuove:
- **Grn Mix** (quanto si sente la nuvola, ±60 % a profondità 100 %), **Grn Size** (lunghezza dei
  granelli, fino a ±2 ottave), **Grn Dens** (granelli al secondo, fino a ±2 ottave), **Grn Spry**
  (quanto indietro pescano, ±60 %);
- **Str Mix** (quanto si sentono le corde, ±60 %), **Str Dcy** (quanto suonano a lungo, fino a ±2
  ottave), **Str Brt** (corde più scure o più brillanti, ±60 %).
Si sommano alle manopole delle pagine CLOUD e RESONATE e restano nei loro limiti. Prova così:
1. Pagina **CLOUD**: Grain Mix 30 %. Pagina **MOD**: Mod1 Src *LFO 2*, Dest *Grn Mix*, Depth 50 %:
   la nuvola respira, entra ed esce lentamente.
2. Mod2 Src *LFO 3*, Dest *Grn Size*, Depth 40 %: i granelli si allungano e si accorciano.
3. Pagina **EXPRESS**: Press Dest 1 *Grn Mix*, Press Amt 1 70 %; Wheel Dest 1 *Str Mix*, Wheel Amt 1
   70 %. Anche con Grain Mix e Str Mix a 0: premendo forte sui pad appare la nuvola, alzando la
   rotella entrano le corde (una route su Grn Mix / Str Mix accende lo stadio da sola).
- Tre preset nuovi (47–49): **MOV Breathing Cloud** (nuvola che respira, granelli che crescono e
  si sparpagliano), **MOV Tidal Strings** (Re minore, corde che vanno e vengono come una marea,
  più chiare e più scure) e **EXP Cloud Breath** (Sol lidio: la pressione apre una nuvola un'ottava
  sopra, la rotella porta tre ottave di corde).
- Niente click: i mix scivolano in 128 campioni, Size / Dens cambiano i granelli successivi.
  MUTATE non usa queste destinazioni (le mutazioni restano quelle di prima).
- **Attenzione alle automazioni**: i menu Dest sono passati da 11 a 18 voci. I progetti e i
  preset salvati tengono la loro destinazione (e CAPTURE resta *Exact*); ma un'automazione del
  sequencer registrata su un parametro **Dest** con la 1.18 o prima può ora puntare a un'altra
  destinazione: registrala di nuovo. Lo stesso vale per **Morph Target** (ora 50 preset).
- Lo Spectral Freeze non ha una destinazione (non ha una manopola continua).

## 6l. Texture: suonare un file WAV con ogni nota (pagina CLOUD, tasto 3 premuto tre volte, ultime due colonne; 1.20)
Ogni voce può suonare un **file WAV** al posto (o insieme) degli oscillatori: un coro, del vetro,
il vento, un organo, delle campane, oppure le tue registrazioni. Il file viene letto lentamente,
in loop, all'altezza della nota che suoni, e passa dal filtro, dall'inviluppo e da tutti gli
effetti come gli oscillatori. È spento finché non alzi **Tex Mix**.
1. Premi il tasto funzione 3 tre volte (HARMONY → STARS → **CLOUD**).
2. Suona un accordo (o tienilo con HOLD) e alza **Tex Mix** (fader in fondo alla terza colonna): 0 = solo
   oscillatori, 50 % = metà e metà, 100 % = solo la texture. Il volume resta simile.
3. Colonna **TEXTURE**: **Texture** sceglie il file (slot 1–8: *Choir*, *Glass*, *Wind*, *Organ*,
   *Bells* sono quelli di fabbrica, *Empty* = una texture interna generata); **Tex Pitch**: *Key*
   (segue la nota), *Key −12* / *Key +12* (un'ottava sotto / sopra), *Fixed* (sempre l'altezza
   del file); **Tex Pos**: da che punto del file parte.
4. Colonna **TEX MOTION & TONE**: **Tex Scan** è la velocità con cui scorre il file (0 = fermo su un punto,
   "congelato", 100 % = velocità reale); **Tex Grain** è la lunghezza delle due finestre che
   leggono il file (corte = granuloso e animato, lunghe = morbido, più vicino all'originale).
   Altezza e velocità sono indipendenti: puoi fermare la texture senza fermare il suono.
5. Stessa colonna, in basso: **Tex Tone** (50 % = neutro, meno = più scuro, più = più brillante) e
   **Tex Width** (larghezza stereo; 0 % = mono).
- Cambiare texture o posizione non fa click: le finestre nuove leggono il nuovo file e le vecchie
  sfumano. Il loop è già sfumato quando il file viene caricato.
- Prova i preset **TEX Choir Veil** (un pad morbido che si scioglie nel coro), **TEX Organ Memory**
  (organo scuro un'ottava sotto, nastro e Memory) e **TEX Bell Garden** (campane che scorrono piano
  sopra un pad in Do lidio, Lush).
- Cambiare preset imposta la texture del preset (quelli vecchi la spengono); i progetti vecchi si
  aprono con la texture spenta. Il Morph fa scivolare Mix, Scan, Pos, Grain, Tone e Width; Texture
  e Tex Pitch restano i tuoi. MUTATE non tocca la texture. **Morph Target** ora ha 53 preset: un'
  automazione registrata con la 1.19 può puntare a un preset vicino (i progetti salvati sono a posto).
- CPU: con la texture su tutte le 8 voci circa +12 % nel caso peggiore in *Normal*; a Tex Mix 0 non
  costa nulla. Memoria: circa 5 MB per istanza con le 5 texture di fabbrica.

### Aggiungere i tuoi WAV sull'MPC
1. Sul drive dove hai installato Nebula apri la cartella
   **`VST2 Plugins/KD - VST - Nebula/Content/Textures/`** (sull'SSD esterno del Live III, per
   esempio `MPClive3SSD/VST2 Plugins/KD - VST - Nebula/Content/Textures/`) e copia lì i tuoi file
   `.wav` (dal computer con il drive collegato, oppure con il browser file dell'MPC / modo Computer).
2. **Formato**: WAV mono o stereo, 8/16/24/32 bit o float, qualsiasi frequenza di campionamento
   (viene convertita una volta al caricamento). Si usano **al massimo 20 secondi** per file e **al
   massimo 8 file**, in ordine alfabetico (maiuscole e minuscole contano uguali): i primi 8 sono gli
   slot 1–8. I file di fabbrica si chiamano `01 …` – `05 …`, quindi un file che comincia con una
   lettera va dopo di loro (slot 6–8). Per metterlo prima dagli un numero all'inizio, oppure cancella
   i file di fabbrica che non usi. I file che iniziano con un punto (i `._…` lasciati dal Mac) sono
   ignorati.
3. **Intonazione**: Nebula considera ogni file in **Do2** (come l'MPC chiama le note: MIDI 48, 130,81
   Hz), a meno che il nome finisca con una nota dopo uno spazio, `_` o `-`, per esempio
   `Violoncello_A1.wav` (La1 = MIDI 45, 110 Hz), `Pad-F#2.wav`, `Ronzio Eb1.wav` (nomi MPC: C3 = MIDI
   60). Per rumori e ambienti senza nota usa **Tex Pitch Fixed**.
4. **Ricarica**: la cartella viene letta quando l'istanza di Nebula viene creata. Per vedere i file
   nuovi aggiungi un nuovo Nebula, ricarica il progetto o riavvia l'MPC (un'istanza già aperta tiene
   la sua lista). La manopola **Texture** mostra il nome del file (8 caratteri, senza il numero iniziale).
5. **Memoria**: ogni istanza tiene le texture in RAM: le 5 di fabbrica occupano circa 5 MB, 8 file
   stereo da 20 s circa 27 MB per istanza. Il caricamento avviene all'avvio del plugin, mai mentre
   suona.
6. Un file illeggibile, troppo corto (meno di ~50 ms) o muto lascia il suo slot sulla texture interna:
   il suono non sparisce mai.
7. **I progetti ricordano il nome del file**, non solo lo slot: se aggiungi o togli file e gli slot si
   spostano, il progetto ritrova il suo file. Se il file non c'è più il progetto si apre lo stesso, il
   la manopola Texture mostra **Missing** e suona la texture interna; rimetti il file (stesso nome) e ricarica,
   oppure scegline un altro.
8. **Attenzione agli aggiornamenti**: installare una nuova versione di Nebula (copiando sopra la nuova
   cartella `KD - VST - Nebula`, o con `tools/mpc_remote.py … update`) sostituisce anche `Content/`:
   **tieni una copia dei tuoi WAV** e ricopiali dopo l'aggiornamento.

## 6m. Filtri, shimmer, subarmoniche, Cross FM (1.31–1.34)
Quattro aggiunte al suono; tutte spente di default (i preset e i progetti di prima suonano identici).
1. **Filtro multimodo** (pagina FILTER, tasto 2 premuto tre volte): **Flt Mode** sceglie LP (quello di
   sempre), BP, HP, Notch o **Comb** (risonanza metallica intonata sul Cutoff: prova Cutoff basso e
   Resonance alta). **Flt2 Mode** accende un secondo filtro che segue il primo a **Flt2 Offset** ottave;
   **Flt Route** Series (uno dopo l'altro) o Parallel (affiancati: due BP = due "vocali"). **Flt FM** fa
   vibrare il cutoff alla frequenza della nota: ringhio e brillantezza. Prova i preset **FLT**.
2. **Shimmer** (pagina REVERB, tasto 4 premuto due volte, seconda colonna): **Shim Intvl** ora vale anche
   in Classic (+12, +7, +19, −12); **Shim Blend** aggiunge una seconda voce una quinta sopra; **Shim Mode**
   **Reverse** (lo shimmer al contrario), **Swell** (a ogni nota il riverbero si apre lentamente, come un
   riverbero inverso) o **Both**. Preset **SHM**.
3. **Subarmoniche** (pagina OSC MOD, tasto 2 premuto quattro volte): **Sub1 Div / Sub1 Level** aggiungono
   l'oscillatore 1 diviso per 2…16 (Sub2 per l'oscillatore 2), con la sua forma d'onda: /3 e /5 danno un
   colore minore profondo; divisioni alte sulle note basse diventano un ritmo. **Pulse Poly / Strum Poly**
   (pagina ORBIT, quarta colonna) fanno suonare Pulse e Strum in poliritmo (3:2, 4:3, 5:4…). Preset
   **SBH** e i due poliritmi della famiglia **PLS** (*PLS Three Over Two*, *PLS Five Four Harp*: fino alla
   1.47 si chiamavano PLY).
4. **Cross FM** (pagina OSC MOD, terza colonna): le voci si modulano tra loro. Suona un accordo di 2–4
   note e alza **Cross FM**: **Pairs** (a coppie, dal basso), **Chain** (in catena) o **Self** (dentro ogni
   voce l'oscillatore 2 modula l'1: campane FM). **XFM Tone** scuro = morbido, chiaro = metallico. Preset
   **XFM**.

## 6n. Inviluppo completo (pagina FILTER, tasto 2 premuto tre volte, ultime due colonne; 1.35)
Oltre ad **Amp Attack** e **Amp Release**: **Amp Decay** e **Amp Sustain** (con Sustain 100 % il suono resta
quello di prima; a 0 % ogni nota si spegne da sola, anche col tasto premuto: arpe e pizzicati), **Atk Curve**
(Punchy, Natural, Linear, Swell) e **Rel Curve** (Fast, Natural, Straight). Preset **ENV**.

## 6o. Le lacune chiuse (1.36)
- **Water Sync** (pagina ORBIT): le gocce intonate cadono su una griglia a tempo (1/4 … 1/16); col
  sequencer che suona, la stessa battuta dà la stessa acqua. L'acqua ora entra anche in **CAPTURE /
  RECALL** e nel progetto.
- Otto destinazioni nuove nella matrice e in Express: Vowel, Fmt Mix, Reso Mix, Tex Mix, Tex Scan, Wtr Lvl,
  Pulse, Strum.
- **MUTATE** muove anche Texture, Water, Mono Freq, Pulse e Strum, ma solo se sono già accesi (con i lock).

## 6p. Nuove sorgenti di modulazione (pagina EXPRESS, tasto 6 premuto cinque volte, terza e quarta colonna; 1.37, 1.44)
In **Mod Src** compaiono **Chaos** (un attrattore di Lorenz: si muove sempre senza mai ripetersi),
**Walk** (una passeggiata casuale che non salta mai), **Follow** (segue il volume del drone) e **Vox LFO**
(un LFO per ogni voce: su Pitch ogni nota vibra per conto suo). Le velocità sono sulla pagina EXPRESS (colonne FREE SOURCES e RESPONSE).
Dalla 1.44 Chaos, Walk e Vox LFO entrano in **CAPTURE / RECALL** e nel progetto: un momento richiamato
rifà esattamente lo stesso caos.

## 6q. Macro (pagina QUICK, seconda colonna; pagina MACROS, tasto 6 (dalla 1.60); MAC B-C, tasto 6 premuto due volte (1.83); 1.38, 1.47, 1.48, 1.53)
Quattro manopole **Macro 1–4** (seconda colonna di QUICK e di MACROS), ognuna con tre destinazioni (**Mac Dest
A / B / C**, una delle 26 della matrice) e tre profondità (**Mac Amt**, ±100 %). Su MACROS ogni riga è una
macro: la Macro, la sua destinazione A e quanto la muove, una accanto all'altra; le route B e C sono su MAC
B-C. Dalla 1.48 **ogni preset** imposta le quattro macro e il valore dice cosa fanno ("Bright 40 %"):
**Macro 1** Bright (o Dark su un preset brillante), **Macro 2** Shine, **Macro 3** Layer o Wide, **Macro 4** il
modulo del preset (Water, Texture, Grain, Strings, Pulse, Strum, Vowel, Ring) oppure Echo / Reverb. Una Macro
senza destinazione A appare grigia (hai tolto la route). A 0 % il suono è quello del preset: girale durante la
performance. I preset **MAC** hanno macro disegnate a mano (prova *MAC Dawn Ritual*).

## 6r. Progressioni di accordi (pagina HARMONY, tasto 3, quarta colonna; 1.39, 1.42)
**Chord Prog** fa camminare il drone da solo su una progressione (I-IV, I-V, I-vi-IV-V, i-VI-III-VII,
ii-V-I, il circolo delle quinte, Drift); **Prog Bars** quante battute per accordo, **Prog Glide** il tempo
per scivolare al successivo. Col sequencer che suona segue la posizione del brano.
**Prog Mode** (1.42): *Parallel* sposta tutto il drone dello stesso intervallo (l'accordo resta maggiore o
minore com'è); *Diatonic* sposta ogni nota degli stessi gradi della scala, così l'accordo cambia qualità
come vuole il grado: in Do, I-vi-IV-V diventa Do maj7, La m7, Fa maj7, Sol 7. Funziona su note tenute,
Drone Voices e Harm Drift insieme, sempre dentro la scala. Imposta una **Scale** (prima colonna della stessa pagina) per
l'effetto pieno. Preset **PRG** (i tre *PRG Diatonic*: suona la tonica, Do o La).
Dalla **1.56**, in *Parallel* l'accordo si porta dietro tutto il cielo: le **stelle** di Constellation, le
**corde simpatiche** (Strings), le gocce intonate di **Water** e le scintille di Hawking del buco nero
seguono l'accordo invece di restare nella tonalità. Una stella che suona scivola insieme al drone nel
Prog Glide, le corde si riaccordano scivolando (senza ripartire, senza click), una goccia nuova cade già
sull'accordo nuovo mentre quella che sta suonando tiene la sua nota. Con un Prog Glide molto corto (sotto
~150 ms) le corde invece sfumano e ripartono sulle note nuove. In *Diatonic* non cambia nulla: stelle e
gocce prendono già le note dell'accordo e le corde suonano la scala, che contiene ogni accordo. Si somma
al Redshift del buco nero. Prova: *PRG Pop Drone*, poi accendi CONSTELL (pagina STARS) e alza Str Mix.

## 6s. Looper (pagina HOR LOOP, tasto 1 premuto cinque volte; 1.40, 1.43)
**LOOP REC** registra 1–16 battute di quello che suona Nebula (sulla battuta, se il sequencer va);
**Loop** la fa suonare sotto quello che suoni dopo. **Loop Speed** (25–200 %, come un nastro), **Loop Rev**
(al contrario), **Loop Level**, **Loop Grain** (la ripresa diventa una nuvola granulare). Dalla 1.43 una
ripresa arriva a **64 s** (16 battute fino a 60 BPM) nella stessa memoria. La ripresa non si salva col
progetto. Preset **LOOP**. La prima volta che accendi il looper di un'istanza, Loop mostra **Loading** per
un attimo (Nebula prepara la sua memoria, pochi centesimi di secondo), poi torna da solo allo stato normale
(dalla 1.52.1; prima restava scritto "Load").

## 6t. Spazio binaurale per le cuffie (pagina MOVE, prima colonna; 1.41, 1.45)
**Binaural** trasforma i Pan del movimento (Gravity, Flyby, Pan della matrice) in posizioni attorno alla
testa: l'orecchio lontano sente il suono un po' dopo e più scuro. **3D Depth** dosa l'effetto. Dalla
1.45 l'orbita di **Gravity** gira davvero intorno alla testa e un **Flyby** che si allontana passa
**dietro** di te: gli acuti si scuriscono come dietro l'orecchio. Usa le cuffie e prova *MOV Binaural
Orbit* e *MOV Headphone Flyby*.

## 6u. Il buco nero (pagina HOR LOOP, tasto 1 premuto cinque volte; 1.53, preset BHL 1.54)
Premi **PLAY** (tasto 1) fino alla quinta pagina, **HOR LOOP**. La prima colonna è il buco nero, la seconda il looper, la
terza HOLD come su QUICK, la quarta la riproduzione del loop con **Sparks** in fondo.
- **Horizon** (0–100 %): quanto sei vicino al buco nero. A 0 Nebula suona esattamente come prima. Salendo
  il **tempo rallenta** (il respiro del filtro, l'evoluzione, gli LFO, Gravity, drift, wow e le stelle libere
  quasi si fermano, gli echi si allungano), l'**intonazione scende** (tutto insieme: drone, accordo, stelle,
  acqua, corde) e il suono si **scurisce**; un **disco di accrescimento** di rumore comincia a girarti
  intorno alla testa, sempre più veloce (meglio in cuffia); l'unisono si **stira** ("spaghettificazione");
  ogni tanto escono delle **scintille di Hawking**, note acute e brillanti (dalla 1.58 più discrete e morbide: seguono il volume del drone, entrano dolcemente e tremolano come stelle). Oltre il **90 %** il riverbero si
  congela (Spectral Freeze): il suono è intrappolato. Il valore dice a che punto sei: *Pull*, *Slow*,
  *Stretch*, *Falling*, *Trapped*.
- **COLLAPSE** (ogni pressione conta): la prima volta **ci cadi dentro**, Horizon scivola fino al 100 % in
  **Fall Time** (5–60 s, 20 s di base); la seconda è il **buco bianco**: rimbalzi fuori fino al valore della
  manopola Horizon, con una raffica di scintille. Il pad mostra *Falling*, *Inside*, *Bounce*, *Ready*.
  Cambiare preset durante la caduta non la ferma.
- **Redshift** (da 0 a −12 semitoni, −12 di base): di quanto scende l'intonazione all'orizzonte; *Darker* (0)
  = solo più scuro, l'intonazione resta.
- **Sparks** (1.59, 0–100 %): quante scintille di Hawking escono. *Off* = nessuna; *Sparse* (50 %, di base) =
  poche, solo da Horizon 60 % in su, al massimo circa una al secondo; *Shower* (100 %) = tante come nella 1.58
  (da Horizon 35 %). Dalla 1.59 hanno anche un suono più caldo, come una celesta lontana invece del vetro. Più scintille, un po' più forti; anche la raffica del buco bianco segue Sparks. Tutti i
  preset sono a 50 %, tranne *BHL Hawking Sparks* (100 %).
- **Horizon è anche una destinazione** della matrice, delle Macro e di Express (la 27ª della lista): un LFO
  lento o una Macro possono tirarti dentro. MUTATE non tocca mai il buco nero.
Prova: un accordo con HOLD, Horizon al 30 %, poi **COLLAPSE** e ascolta i 20 secondi di caduta; quando il pad
dice *Inside*, ripremi per il rimbalzo.

**I preset BHL (1.54)**, in fondo alla lista: otto suoni fatti per il buco nero. In tutti la **Macro 1 è
Horizon** (in *Singularity* ti tira fuori). Restano intonati: o il buco scurisce soltanto (Redshift 0), o il
suono sta esattamente una quarta, una quinta o un'ottava sotto, così quello che suoni resta nella tonalità.
- **BHL Init**: Start Here vicino al buco (Horizon 50 %). Il punto di partenza.
- **BHL Slow Fall**: un pad scuro una quinta sotto; premi COLLAPSE e scende all'ottava in un minuto intero.
- **BHL Accretion Disk**: un coro con i grani e il disco di rumore che ti gira intorno (in cuffia).
- **BHL Hawking Sparks**: un drone di vetro nel buio, con scintille brillanti che escono.
- **BHL White Hole**: un coro luminoso fuori dal buco (Horizon 0): COLLAPSE cade di un'ottava in 8 secondi,
  ripremi per il rimbalzo.
- **BHL Spaghetti**: un muro di onde a dente di sega una quarta sotto; verso l'orizzonte l'unisono si stira.
- **BHL Event Horizon**: un drone profondo con le subarmoniche, sospeso proprio sul bordo (86 %): la Macro 1 lo
  fa cadere oltre, dove il riverbero si congela.
- **BHL Singularity**: dentro (100 %): un'ottava sotto, il tempo fermo, il riverbero congelato, le corde che
  risuonano. La Macro 1 ti riporta fuori.

## 6v. Ancora più cose da muovere (pagine MOD / EXPRESS / MACROS; 1.55)
In fondo a ogni lista **Dest** (slot Mod, Macro, pressione, rotella) ci sono 14 destinazioni nuove:
- **Cross FM**, **XFM Tone**: un LFO o una Macro rendono il drone più ruvido o più morbido.
- **Sub1 Lvl**, **Sub2 Lvl**: le subarmoniche respirano; **Sub Div** le fa scendere o salire a scalini
  (/2 /3 /4 /6 /8 /12 /16) senza click.
- **Amp Sus**, **Atk Crv**, **Rel Crv**: la forma dell'inviluppo; una route su Amp Sus non spegne mai il
  drone tenuto.
- **Flt Mode**, **F2 Mode**: il filtro cambia tipo a scalini (LP, BP, HP, Notch, Comb), con una dissolvenza
  di 15 ms; **F2 Ofs** sposta il filtro 2 (±3 ottave), **Flt FM** la sua modulazione.
- **Shm Blnd**, **Shm Mode**: la seconda voce dello shimmer e il suo modo (Normal, Reverse, Swell, Both).
Le destinazioni "a scalini" cambiano solo quando la route si è davvero spostata (un LFO lento non sfarfalla
tra due valori). Una route può accendere un modulo che è a 0 (Cross FM, una subarmonica, Flt FM, Shim Blend).
Le route che avevi restano come erano.
Prova: Mod 1 = LFO 1 (Square, lento) → **Flt Mode**, Depth 50 %: il filtro cambia carattere a ogni mezzo giro.

## 6w. Il pad XY (pagina PERFORM, tasto 1, quarta colonna; 1.57, su LIVE dalla 1.60, PERFORM dalla 1.79)
Un dito muove due cose insieme: trascina **in orizzontale** per **XY X**, **in verticale** per **XY Y**. In basso
a sinistra è il riposo (0 %); più ti allontani, più succede. È fatto per gesti lenti, in diagonale.
- **Cosa muove lo decide il preset.** Nei preset **BHL**: in orizzontale **dentro il buco nero** (Horizon,
  quanto la Macro 1; in *Singularity* fuori). In tutti gli altri: in orizzontale **più brillante** (più scuro
  se il preset è già brillante), in verticale **più spazio** (riverbero). I valori lo dicono: *Horizon 40 %*,
  *Bright 40 %*, *Reverb 70 %*.
- Gli stessi due valori sono sui **Q-Link 8 e 4** della pagina (le due righe del pad): girali per movimenti precisi,
  il cursore si sposta. Sopra il pad (1.79) ci sono **SET AS BED** e **NEW CHORD** del DUO.
- **I tuoi gesti**: XY X e XY Y sono anche **sorgenti** della matrice (in fondo alla lista Src, dopo Vox LFO).
  Ogni preset li ha già negli slot 8 e 7 (pagina **MOD 5-8**): cambia lì destinazione o profondità e il pad
  muove quello che vuoi, una qualsiasi delle 41 destinazioni.
- Il pad scivola (~80 ms): un salto del dito non fa click. Si salva col progetto; cambiando preset torna a
  riposo; **MUTATE non lo tocca mai** (né i suoi slot).
- A riposo tutto suona esattamente come prima. Un progetto della 1.56 ha i suoi slot: lì il pad non muove nulla
  finché non lo colleghi tu.
Prova: **BHL Slow Fall**, un accordo con HOLD, poi porta piano il dito dal basso a sinistra in alto a destra:
il drone scende verso l'ottava e si apre nello spazio.

## 6x. Dal vivo: scene, viaggio, suoni (pagine PERFORM, JOURNEY, SOUNDS, MIXER; 1.60)
**PERFORM** (LIVE fino alla 1.78) è la pagina da palco (tasto 1, prima pressione): tutto quello che suoni dal vivo,
così puoi restare lì. A sinistra **MUTATE, COLLAPSE, FADE OUT, JOURNEY**, poi le 4 **Macro** (Swell, Space, Power,
Fall o quelle del preset), poi **STORE**, HOLD e gli **8 pad delle scene**, a destra **SET AS BED** e **NEW CHORD**
del DUO sopra il **pad XY**.
- **Salvare una scena**: accendi **STORE**, tocca un pad (1–8): il suono di adesso è salvato lì e STORE si spegne.
  Ne puoi salvare otto per progetto; si salvano col progetto.
- **Suonare una scena**: tocca il suo pad. Il suono ci scivola in **Scene Glide** (pagina JOURNEY; 4 s, 0 = subito).
  Se durante il passaggio giri una manopola, quella resta tua. Il valore dice dove sei: *Scene 3*, *To 3 40%*.
- **Il viaggio** (pagina **JOURNEY**, tasto 5 premuto cinque volte): con almeno due scene salvate tra 1 e 4, accendi
  **JOURNEY** e Nebula va da sola 1 → 2 → 3 → 4, ogni tappa in **Leg Time** (1–20 min) con la sua **Leg Curve**
  (Smooth, Linear, Slow In, Slow Out, Hold); **Jrny Loop** decide se ricomincia. Il valore è la mappa: *1>3 2:10*.
- **A tempo**: **Quantize** (pagina JOURNEY) a 1, 2, 4 o 8 battute: con l'MPC in play, scene, MUTATE e COLLAPSE
  partono sulla battuta (il valore lo dice: *Scene 3 bar*).
- **I suoni** (pagina **SOUNDS**, tasto 1 premuto tre volte; 1.73): a sinistra tocca un tipo (Pads, Drones, Brass…),
  a destra tocca un suono. Le frecce mostrano gli altri. *Now playing* dice sempre quale suono senti. Con **Seamless**
  (es. 8 s) il cambio scivola dal suono che senti al nuovo, senza salti: vale anche per la lista preset dell'MPC.
- **Il mixer** (pagina **MIXER**, tasto 6 premuto sei volte: dalla 1.79 è l'ultima pagina, quella delle impostazioni): **Mute** di Water, Stars, Grain, Strings, Texture
  con dissolvenza (Mute Fade); **Swell In** fa nascere il drone piano dopo il silenzio; **FADE OUT** sfuma tutto,
  code comprese, in **Fade Time** (il finale); **Safety** trattiene i salti di volume (COLLAPSE, MUTATE).
- **Pad e manopole esterne**: **Pad Notes** trasforma 28 note in pulsanti (scene, gli 8 preferiti, mute, COLLAPSE, MUTATE,
  FADE OUT, JOURNEY, STORE, HOLD); **CC Map** *MPK 70-77* mette le 8 manopole di un MPK mini su Macro 1–4, XY X,
  XY Y, Horizon e Space (si agganciano quando raggiungono il valore: niente salti). Le tabelle sono nel [manuale](docs/MANUAL.md#pad-map).
- Tutto a riposo (None / Off): Nebula suona esattamente come prima.
Prova: *Start Here* con HOLD; STORE + pad 1. Alza Macro 1 e Macro 2, STORE + pad 2. Gira Macro 3 e il pad XY,
STORE + pad 3. Ora tocca 1, 2, 3 e senti i passaggi; poi Leg Time 1 min e **JOURNEY**: Nebula viaggia da sola.
Alla fine **FADE OUT**.

## 6y. DUO: il tuo drone sotto, il tuo solo sopra (pagina DUO, tasto 1 premuto quattro volte; 1.77)
Due Nebula complete insieme: il **BED** è il drone che resta sotto, il **SOLO** è quello che suoni sopra. Tutti e due sono
suoni tuoi.

**Crea il tuo BED**
1. Scegli un suono e modificalo come vuoi, su qualsiasi pagina.
2. Tieni un accordo.
3. Sulla pagina DUO tocca **SET AS BED**: quel suono e quelle note vanno sotto e continuano senza interrompersi. Togli le mani.
4. Scegli un altro suono (SOUNDS, o la lista dell'MPC) e suonaci sopra. Il BED non cambia.

**Torna a modificare il BED quando vuoi**
- **EDIT: BED**: tutte le pagine, i Q-Link, le Macro, il pad XY e i preset ora lavorano sul BED. La tastiera suona sempre il SOLO.
- **EDIT: SOLO**: torni al solo. Non si perde niente e non si sente nessuno stacco.
- In alto a sinistra ogni pagina dice cosa stai modificando. Col BED la scritta è **arancione**, con una cornice arancione
  intorno allo schermo. Toccala per passare dall'uno all'altro.

**Dai un altro accordo al BED**: tocca **NEW CHORD** e suonalo. Quando lasci i tasti, la tastiera torna al SOLO.
NEW CHORD c'è anche su PERFORM (1.79).

**NEW CHORD da un pad** (1.79): sulla pagina DUO, colonna 4 in basso, **Chord Pad** sceglie la nota di un pad o di un
tasto (*Off* di base; il valore mostra la nota, es. *C1 (36)*). Quella nota non suona più: un tocco è NEW CHORD, un
secondo tocco prima di suonare lo annulla. Vince su Pad Notes se usano la stessa nota. Con DUO spento non fa nulla.

**Il resto**
- **BED Volume**: il livello del BED. **Drama**: in giù scuro e lontano, a 50 % il suono com'è, in su più aperto.
- **Make Room**: il BED si fa un po' da parte mentre suoni. A 0 resta fermo.
- **DUO Pair**: coppie già pronte, se vuoi partire subito.
- **Chords By**: *Played* tiene il tuo accordo. *Left* (un tasto basso), *Pads* (note 36–43) e *Auto* (una progressione a
  tempo) fanno suonare al BED gli accordi della tonalità: i loro controlli compaiono solo allora.
- Per lasciar andare il BED: EDIT: BED e poi HOLD spento, oppure DUO spento.
- Il progetto salva tutti e due i suoni, le note del BED e le regolazioni.
Prova: *Deep Space Drone*, tieni Re–La–Fa, SET AS BED. Poi *Colony Brass* e note lunghe. Poi EDIT: BED e gira Cutoff piano.

## 6z. Modi che si muovono, un Cosmos che muta, il Ping-Pong a piacere (1.80)

1. **Nuove destinazioni** (pagine MOD 1-4 / MOD 5-8, tasto 6; MACROS; EXPRESS): in fondo alla lista Dest, dopo Volume,
   ci sono **Cos Key**, **Cos Wid**, **City Scn**, **CityTone**, **Dly Mode**, **Ens Mode** e **Rev Mode**. Prova: Mod1 Src
   *LFO 1*, Mod1 Dest *Rev Mode*, Mod1 Depth 100 %, LFO1 Rate lento (0,05 Hz): il riverbero passa da Classic a Lush a
   Vast e torna indietro, ogni volta con una dissolvenza completa, senza click. Con *Dly Mode* gli echi passano da
   Stereo a Ping-Pong; con *City Scn* la città cambia quartiere da sola.
2. **MUTATE con il Cosmos** (pagina MUTATE, tasto 5 premuto tre volte): con COSMOS acceso ogni pressione varia anche il
   cielo: Cosmos Key, Width, Tone e le voci che suonano già (whistler, chirp, pulsar, hiss, static). Una voce a 0 resta
   a 0, Cosmos Level resta tuo, **Lock FX** lo tiene fermo. Mut Dir *Livelier* porta più whistler e chirp, *Calmer* meno.
3. **PP Ratio** (pagina FX, tasto 4, colonna 4 in alto; si vede con Dly Mode *Ping-Pong*): il rapporto tra l'eco di
   sinistra e quello di destra. *2:3* è il rimbalzo di sempre; gira fino a *1:1* per un rimbalzo regolare, *3:4* per uno
   più morbido, *1:2* per una destra lunga il doppio. La manopola si aggancia ai rapporti semplici; in mezzo il
   rapporto è libero.
4. I progetti salvati prima suonano come prima: nessuna nuova destinazione è usata finché non la scegli, e PP Ratio
   parte da 2:3.

## 6z2. Accordi a colpi, NEW CHORD nel progetto, la famiglia ORB (1.81)

1. **Chord Bars Taps** (pagina DUO, con Chords By *Auto*): la quinta scelta di Chord Bars, dopo 1, 2, 4 e 8 Bars. Gli
   accordi non seguono più il tempo: ogni tocco di **NEW CHORD** (il testo dice *Next chord*) o della nota di
   **Chord Pad** suona subito l'accordo seguente della progressione, a MPC fermo o in play. Dopo l'ultimo riparte dal
   primo. Prova: Progression *Slow Eclipse*, Chord Bars *Taps*, Chord Pad sulla nota di un pad: ogni colpo di pad è il
   prossimo accordo (1, 6, 4, 5).
2. **NEW CHORD resta in attesa nel progetto**: se salvi mentre NEW CHORD aspetta un accordo (*Play a chord*, DUO acceso),
   il progetto si riapre ancora in attesa. I progetti della 1.80 e precedenti si aprono con NEW CHORD spento, come prima.
3. **ORB** (programmi 201–208, in fondo alla lista dopo NOR): Endless, il Satellite e la Tide sopra i suoni delle altre
   famiglie: ottoni (*Brass Horizon*), il mare (*Lighthouse Tide*), un coro di vocali (*Falling Choir*), il cielo radio
   (*Static Moon*), le corde simpatiche (*Endless Strings*), un sub (*Deep Orbit*), il buco nero (*Tidal Fall*), una
   nuvola di granelli (*Dust Comet*). La Tide muove quello di cui parla il programma: cambia Tide Bars o Tide Time
   (EVOLVE) per un'onda più lenta o più veloce.

## 7. Una performance in 5 passi
1. Preset *DRM Orbit Pad*, HOLD in **Layer**.
2. Suona un accordo grave: diventa il drone. Melodie libere sopra.
3. Alza **Evo Depth** e **Dream** piano piano; accendi **CONSTELL** per qualche stella;
   **CAPTURE** quando arrivi al punto giusto.
4. Batti un pad su C1 per un **FLYBY**; alza **Space** per il finale; **Freeze** sulla coda.
5. **RELEASE** per chiudere, oppure **RECALL** per tornare al momento catturato.

## 8. Registrare il drone
Nebula non esporta WAV da solo. Sull'MPC usa **Bounce to Sample / Bounce to Audio Track** dal menu
della traccia, oppure il **Sampler** con sorgente *Resample*.

## 9. Nebula FX: lo spazio di Nebula su qualsiasi traccia
**Nebula FX** è la versione effetto: tape, ensemble, delay e riverbero shimmer (Classic / Lush,
Freeze) con il motore di evoluzione di Nebula, da mettere su batteria, campioni, voce, Master.
1. Copia anche la cartella `KD - VST - Nebula FX` nella stessa cartella **`VST2 Plugins`**.
2. In uno slot effetto (insert) della traccia scegli **KD → Nebula FX**.
3. Pagina **MAIN**: **Dry/Wet** dosa l'effetto (0 % = segnale intatto), **Rev Mix / Size /
   Shimmer / Bloom** lo spazio, **Freeze** (interruttore) congela la coda; **Evo Depth / Speed**
   lo fanno respirare da solo. Gli effetti non ricevono MIDI: si suona tutto con i Q-Link.
   Dalla 1.8.0 MAIN ripete i controlli principali di SPACE, ECHO, TAPE ed EVOLVE: hanno il **segno
   di collegamento** (due anelli) perché sono lo stesso valore della pagina di dettaglio. Colori di
   famiglia e valori parlanti funzionano come in Nebula (vedi "Come leggere lo schermo").
4. Pagina **EVOLVE**: **CAPTURE / RECALL / RE-EVOLVE** e **Orbit** come in Nebula. Dalla 1.2.0, nella
   quarta colonna (**TEMPO**), **Evo Sync** aggancia l'evoluzione al tempo dell'MPC: al posto di
   Evo Speed compare **Evo Div**, la durata di un "passo" dell'evoluzione in battute (da 1/2 a 32;
   16 battute è vicino al suono di default). Mentre il sequencer suona l'evoluzione segue la
   posizione del brano (stessa battuta = stesso suono); da fermo continua alla stessa velocità.
   Se è acceso anche **Orbit**, comanda Orbit (il giro dura Orbit Len). Il preset non cambia Evo Sync.
5. 35 preset (dalla 1.10.0; i nuovi sono descritti ai punti 7, 9 e 10). I primi otto: *Nebula Space, Infinite Pad, Shimmer Halo, Frozen Hall, Tape Memory,
   Echo Drift, Fifth Cathedral, Dark Abyss*. Dalla 1.1.0 altri tredici, divisi per uso:
   **DRUMS** (*Room Glue, Tape Crush, Shimmer Gate*), **VOX** (*Plate, Slapback, Halo*),
   **SYNTH** (*Wide Ensemble, Dub Delay, Frozen Pad*), **MASTER** (*Subtle Air, Wide Tape*: Dry/Wet
   al massimo 25 %, per il bus Master) e **FX** (*Infinite Freeze, Evolving Drift*). Hanno tutti più o
   meno lo stesso volume, quindi si possono provare uno dopo l'altro. *SYNTH Frozen Pad* e
   *FX Infinite Freeze* partono con Freeze spento: premi **Freeze** per congelare la coda.
   Su MPC più vecchi: **Quality → Eco** (pagina TAPE).
6. **Morph** (dalla 1.3.0; premi il tasto MAIN una seconda volta → pagina **MORPH**): **Morph
   Target** sceglie un preset, **Morph** porta l'effetto dalle tue impostazioni (0 %) a quel preset
   (100 %), senza click e senza cambiare le manopole. Come in Nebula: Freeze, Rev Mode, Shim Intvl,
   Dly Sync / Div, Orbit, Quality ed Evo Sync restano i tuoi; un cambio di preset tiene il Morph.
7. **Grain** (dalla 1.4.0; tasto funzione **6** → pagina **GRAIN**): lo stesso motore granulare di
   Nebula, ma alimentato da quello che entra nell'effetto (dopo Input / Low Cut / Air, prima del
   tape: i granelli passano poi per tape, delay e riverbero). Colonna **CLOUD**: **Grain Size**
   (20–500 ms), **Grain Dens** (granelli al secondo), **Grain Spray** (quanto indietro nel tempo,
   fino a 1 s), **Grain Mix** (fader: 0 % = spento, suono identico alla 1.3). Colonna **PLAY**:
   **Grain Pitch** (menu: 0, +12, +7, −12 semitoni o Random), **Reverse** (quota di granelli al
   contrario), **Grain Spread** (posizione stereo), **Grain Freeze** (smette di registrare: la nuvola
   continua a suonare gli ultimi ~3 s anche quando la traccia tace).
   Quattro preset nuovi (21–24): *DRUMS Grain Scatter* (colpi sparpagliati nello stereo),
   *VOX Grain Choir* (un coro un'ottava sopra la voce), *SYNTH Grain Cloud* (pad e lead in una
   nuvola che deriva), *FX Reverse Grains* (gonfiamenti scuri al contrario: prova Grain Freeze).
   Gli altri preset spengono il Grain; ogni preset parte con Grain Freeze spento e tiene la Quality.
   Con il Morph, Grain Mix / Size / Dens / Spray / Spread / Reverse scivolano verso il preset,
   Grain Pitch e Grain Freeze restano i tuoi. I progetti salvati prima della 1.4 si aprono con il
   Grain spento. CPU: nel caso peggiore (Size 500, Dens 40) circa +2–3 % di un core dell'MPC.
   **Evo Grain** (dalla 1.6.0; pagina **GRAIN**, terza colonna EVOLVE, spento di default): l'evoluzione
   muove anche la nuvola, con delicatezza: Grain Mix tra metà e una volta e mezza la manopola (mai
   sopra 100 %, mai acceso se Grain Mix è 0) e Grain Spray ±30 %, quanto più alto è **Evo Depth**.
   Segue CAPTURE / RECALL / RE-EVOLVE / Orbit come il resto dell'evoluzione. Tre preset nuovi
   (25–27) lo usano: *SYNTH Breathing Grains* (una nuvola che si gonfia e si dirada),
   *VOX Drifting Grains* (un coro una quinta sopra che va e viene), *FX Grain Tides* (maree scure
   un'ottava sotto). Gli altri preset lo spengono; i progetti vecchi si aprono spento. Morph Target
   ora elenca 28 preset (un'automazione registrata con la 1.5 può puntare al preset vicino).
8. **Spectral Freeze** (dalla 1.5.0; pagina **SPACE**, colonna **HOLD**, sotto Width): **Freeze
   Mode** *Classic* è il Freeze di sempre (identico alla 1.4); *Spectral* fa una "fotografia"
   dello spettro del riverbero quando premi **Freeze** e la suona all'infinito con fasi che
   derivano piano: niente loop, niente battimenti, niente calo di volume. Entra sfumando in circa
   mezzo secondo; la traccia continua a passare asciutta. Spegnendo Freeze il riverbero vivo torna
   e lo strato congelato si spegne come una coda (lunga quanto **Size**). Non cambia con i preset;
   i progetti vecchi si aprono in Classic. CPU: circa +17 % sul preset più pesante mentre è
   congelato (≈ +2–3 % di un core dell'MPC), zero quando non lo è.
9. **Strings** (dalla 1.7.0; premi il tasto funzione **6** una seconda volta → pagina **STRINGS**):
   le stesse corde simpatiche di Nebula (vedi 6j), ma eccitate da quello che entra nell'effetto:
   batteria, voce o synth fanno risuonare le corde intonate nella tua tonalità, che continuano a
   suonare dopo il colpo. Stanno dopo Grain e prima del tape, quindi suonano dentro delay e riverbero.
   Colonna **KEY**: **Root** e **Scale** (menu) = la tonalità del brano (*Free* = tonica, 2ª, 4ª, 5ª,
   senza terza: va bene sia in maggiore sia in minore). Non fanno parte dei preset: impostale una
   volta, un cambio di preset le tiene (come Quality). Colonna **STRINGS**: **Str Range** (1 / 2 / 3
   ottave dal Do3 in su), **Str Decay** (quanto suonano, 1–30 s), **Str Bright** (scuro … brillante),
   **Str Mix** (fader: 0 % = spento, suono identico alla 1.6). Colonna **SPACE**: **Str Spread**
   (larghezza stereo) e **Str Detune** (leggera stonatura per corda: battimenti lenti).
   Cambiare Root / Scale mentre le corde suonano non fa click: le corde spostate sfumano e ripartono
   sulla nota nuova. Tre preset nuovi (28–30): *DRUMS Ringing Strings* (i colpi fanno cantare le
   corde nella tonalità), *VOX String Halo* (un alone d'arpa intorno alla voce), *SYNTH Sympathy*
   (pad e accordi che fioriscono in un letto di corde, 3 ottave). Gli altri preset spengono le corde;
   i progetti vecchi si aprono con le corde spente. Con il Morph scivolano Str Mix / Decay / Bright /
   Spread / Detune; Str Range, Root e Scale restano i tuoi. Morph Target ora elenca 31 preset.
   Corde per Quality: Eco 6, Normal 10, High 16; solo intonazione Equal (in Nebula FX non c'è la
   pagina HARMONY). CPU: nel caso peggiore (Mix 100, Decay 30 s, 3 ottave) circa +18 % sul preset più
   pesante in Normal (≈ +1,5–2,5 % di un core dell'MPC).
10. **Novità della 1.10** (le stesse di Nebula, dove hanno senso per un effetto; tutto spento di
   default, i preset e i progetti di prima suonano uguali):
   - pagina **SPACE**, colonna **SHIM VOICES**: **Shim Blend** (una seconda voce di shimmer una quinta
     sopra) e **Shim Mode** (*Reverse* = shimmer al contrario; *Swell* = lo spazio si chiude a ogni
     attacco del segnale in ingresso e si riapre lento: bello su voce e accordi radi). **Shim Intvl**
     ora vale anche in Classic.
   - pagine **MACROS / MACRO AMT** (tasto MAIN premuto tre e quattro volte): quattro **Macro**, tre
     destinazioni ciascuna (Size, Shimmer, Rev Mix, Dly Mix, Air, Width, Pan, Dry/Wet, Grain, Strings…).
   - pagina **MOD** (tasto EVOLVE premuto due volte): quattro slot **Mod Src → Mod Dest** con
     **Chaos**, **Walk** o **Follow** (il volume di quello che entra). Follow su Rev Mix con profondità
     negativa = riverbero che si apre nelle pause.
   - pagina **SOURCES** (tasto EVOLVE premuto tre volte): le velocità delle sorgenti e lo spazio
     **Binaural** / **3D Depth** per le cuffie (il Pan del segnale effettato diventa una posizione 3D).
   Quattro preset nuovi (31–34): *SYNTH Reverse Halo*, *VOX Ducked Bloom*, *FX Chaos Orbit* (cuffie),
   *SYNTH Macro Space* (macro Space, Echo, Grain, Dark). Su un MPC Sample le manopole Knob FX restano
   le stesse.

## Consigli
- Se l'MPC fatica (soprattutto i modelli più vecchi), metti **Quality** su *Eco* e abbassa
  **Voices** e **Unison** (pagina TEXTURE). Con molte tracce, **CPU Guard** su *40 %* lascia che sia
  Nebula ad alleggerirsi da sola quando serve.
- Le code del riverbero arrivano a 30 s: è normale che il suono continui dopo RELEASE.
