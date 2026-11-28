# Scheda dei controlli (PDF stampabile)

`Nebula-scheda.pdf` è la scheda riassuntiva in italiano di **Nebula** (instrument) e **Nebula FX**
(effect), formato A4, pensata per la stampa in bianco e nero: un'apertura con flusso del segnale,
navigazione e Q-Link, poi una sezione per ogni pagina della UI nell'ordine dell'MPC (griglia 4 × 4
con il numero della Q-Link, e per ogni controllo cosa fa, valori, predefinito, consiglio), e in
fondo l'elenco dei preset.

## Da dove vengono i dati

| Cosa | Fonte |
|---|---|
| Pagine, posizione dei controlli, tipo (manopola, fader, menu…), condizioni "solo se" | `plugins/<P>/ui.json` |
| Tasti funzione e sotto-pagine, titoli delle colonne, sottotitoli | `GROUPS`, `CAPTIONS`, `SUBTITLES` in `plugins/<P>/make_skins.py` (letti, non eseguiti) |
| Nomi, scelte, valore predefinito, elenco dei preset | `plugins/<P>/build/params.json` (scritto da `tools/build.py`) |
| Range min … max e unità, interruttori on/off | le dichiarazioni `addParam(...)` in `plugins/<P>/src/` |
| Famiglie di colore (barretta accanto al nome) | `FAMILIES` / `FAMILY_PATTERNS` in `plugins/Nebula/skin_build.py`, colori `FAMILY_RGB` in `skin_art.py` |
| Versione | `plugins/<P>/plugin.json` |
| Testi (cosa fa, consigli, scopo delle pagine, preset, apertura) | `texts_it.json` (questa cartella) |

I controlli che compaiono su più pagine sono segnati da soli (○○, come i due anelli dello schermo:
"condiviso: stesso valore anche su …"). I valori parlanti ("Latch: holds", "On: frozen") e le unità
dei predefiniti arrivano da `params.json`, cioè dal `formatValue` del plugin. La famiglia è una
barretta colorata a sinistra (grigia in bianco e nero) e, nella tabella, una parola (tonalità,
spazio, movimento, livello, timbro).

## Rigenerarlo

Serve Python 3 con `reportlab`:

```powershell
python -m pip install reportlab
```

Poi, dalla radice del repository (dopo una build, così `build/params.json` è aggiornato):

```powershell
python tools/build.py plugins/Nebula --target native
```

```powershell
python tools/build.py plugins/Nebula/NebulaFX --target native
```

```powershell
python plugins/Nebula/manual/make_cheatsheet.py
```

Opzioni: `--out FILE` (altro PDF), `--texts FILE` (altri testi), `--root DIR` (leggere ui.json,
sorgenti e params.json da un'altra copia del repository, per esempio un worktree di un commit).

Lo script stampa un `WARN` per ogni controllo, pagina o preset che non ha testo in
`texts_it.json`: dopo una modifica alla UI basta aggiungere quelle voci e rigenerare.

## Scrivere i testi

`texts_it.json` ha una voce per plugin (`plugins[]`) con:
- `intro`: paragrafi di apertura (`cosa`, `navigazione`, `qlink`) e lo schema `flusso` (righe di
  riquadri; `strong` = riquadri evidenziati); `primi5` (facoltativo, 1.48): i passi numerati di "I primi
  5 minuti", in un riquadro in cima alla scheda;
- `pages.<PAGINA>`: `scopo` (una frase) e una `nota` facoltativa;
- `controls.<Nome>`: `cosa` (una riga), `valori` (facoltativo: sostituisce il range letto dal
  codice), `consiglio` (facoltativo), `no_default` (non mostrare il predefinito). Un `#` nel nome vale
  per ogni numero (`LFO# Rate` = LFO1…LFO4 Rate);
- `momentary`: i pulsanti che agiscono a ogni pressione;
- `families`: dove leggere famiglie e colori (`skin_build`, `skin_art`); `intro.schermo`: come leggere lo schermo;
- `programs.<Nome preset>`: una o due righe; `programs_intro`: la legenda delle famiglie.

Nei testi `**grassetto**` e `*corsivo*`. I caratteri che il font non ha vengono sostituiti
(per esempio → con ->). Il font è Arial se c'è (Windows, macOS), altrimenti DejaVu Sans o il Vera
di reportlab.
