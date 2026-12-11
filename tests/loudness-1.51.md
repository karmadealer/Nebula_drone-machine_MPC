# Nebula 1.51.0 — factory program loudness

Night phase B (2026-11-29). Measured with `tests/loudtest.cpp` (tests/README.md): every factory program, a
C3 / G3 / E4 chord (velocity 100) held 30 s with the transport running at 120 BPM, 44.1 kHz, block 128.
**LUFS** = integrated loudness, ITU-R BS.1770-4 (K-weighting, 400 ms blocks with 75 percent overlap, gates -70 LUFS /
-10 LU) over 8-30 s (after the attack). **ST max** = loudest 3 s window in that range. **TP** = 4x oversampled
true peak over the whole render, attack included. The program is rendered with its Master 20 dB lower and the
figures are given back at the program's Master, so they are free of the output limiter (threshold -1.5 dBFS)
and soft clip: a TP above -1.5 dBFS would mean the limiter works on that program.

**Target -19.8 LUFS, tolerance +-1 LU.** -19.8 is the median of the bank before (-19.76) and Start Here's own
level (-19.74): the 1.11-1.50 programs had already been level-matched to Init Nebula by RMS, so they sit there
and do not move. The programs outside +-1 LU had their Master moved by (target - LUFS), rounded to 0.1 dB;
nothing else changed (regress / regressq `level`: bit-identical at the reference's Master). Mostly the oldest
programs (NEB, DRM, COS, MEL, FRZ, ABY, MOV, COL, STR of 1.0-1.10, at the default Master -6 dB, 3-7 LU too
loud) and the WTR programs, whose levels were first estimates. No program keeps an own target: the Inits all sit
at -19.5 ... -20.6 LUFS, and the pluck-like programs (DRM Stardust Pluck: a fast attack on the sustained
engine; ENV Pluck Harp; the ARP / PLS programs) sustain or repeat under HOLD, so they are measured like the others.

Before: median -19.76, range -21.55 ... -13.10 LUFS. After: median -19.82, range -20.72 ... -18.80 LUFS; 45 programs changed.
Highest true peak after: -2.13 dBFS (ENV Pluck Harp, unchanged); the raised programs stay at or below -8.3 dBFS.

| # | Program | Master dB before | after | LUFS before | after | ST max after | TP dBFS after |
|---|---|---|---|---|---|---|---|
| 0 | Start Here | -6.0 | -6.0 | -19.74 | -19.74 | -18.95 | -9.73 |
| 1 | NEB Soft Glow | -6.0 | -6.0 | -20.72 | -20.72 | -18.72 | -7.75 |
| 2 | NEB Faded Memory | -6.0 | **-7.7** | -18.08 | -19.78 | -17.89 | -8.23 |
| 3 | NEB Shimmer Halo | -6.0 | **-9.9** | -15.94 | -19.84 | -18.99 | -9.07 |
| 4 | DRM Orbit Pad | -6.0 | **-9.9** | -15.93 | -19.83 | -18.96 | -9.39 |
| 5 | DRM Glass Nebula | -6.0 | **-12.5** | -13.34 | -19.84 | -18.98 | -9.05 |
| 6 | DRM Stardust Pluck | -6.0 | **-8.5** | -17.29 | -19.79 | -17.75 | -3.81 |
| 7 | DRM Velvet Sky | -10.0 | -10.0 | -20.07 | -20.07 | -19.42 | -9.46 |
| 8 | DRM Lullaby Arp | -8.7 | -8.7 | -20.12 | -20.12 | -19.22 | -9.44 |
| 9 | DRM Pulse Clouds | -8.8 | -8.8 | -20.05 | -20.05 | -19.08 | -10.03 |
| 10 | COS Deep Space Drone | -6.0 | **-12.7** | -13.11 | -19.81 | -18.68 | -8.37 |
| 11 | COS Event Horizon | -6.0 | **-12.4** | -13.39 | -19.79 | -19.08 | -9.08 |
| 12 | COS Cosmic Choir | -6.0 | **-12.2** | -13.64 | -19.84 | -18.89 | -8.18 |
| 13 | COS Lush Horizon | -12.4 | -12.4 | -20.04 | -20.04 | -18.86 | -8.54 |
| 14 | COS Pulsar | -6.8 | -6.8 | -19.73 | -19.73 | -18.88 | -8.76 |
| 15 | COS Quasar Arp | -10.8 | -10.8 | -19.89 | -19.89 | -19.02 | -8.89 |
| 16 | MEL Lost Signal | -6.0 | **-10.5** | -15.26 | -19.76 | -18.11 | -7.99 |
| 17 | MEL Faded Postcard | -6.0 | **-10.3** | -15.54 | -19.84 | -18.61 | -8.74 |
| 18 | MEL Old Observatory | -6.0 | **-9.6** | -16.17 | -19.77 | -18.74 | -9.00 |
| 19 | MEL Rainy Window | -4.6 | -4.6 | -19.98 | -19.98 | -18.80 | -8.93 |
| 20 | MEL Broken Radio | -5.3 | -5.3 | -20.08 | -20.08 | -19.32 | -8.73 |
| 21 | MEL Strummed Letter | -7.4 | -7.4 | -20.39 | -20.39 | -19.15 | -8.41 |
| 22 | FRZ Frozen Moon | -6.0 | **-11.5** | -14.32 | -19.82 | -19.31 | -9.67 |
| 23 | FRZ Ice Cathedral | -6.0 | **-12.7** | -13.10 | -19.80 | -19.18 | -8.75 |
| 24 | FRZ Still Aurora | -6.0 | **-12.3** | -13.47 | -19.77 | -18.34 | -9.87 |
| 25 | FRZ Glacier Hymn | -13.4 | -13.4 | -19.93 | -19.93 | -18.97 | -9.04 |
| 26 | FRZ Crystal Arp | -10.3 | -10.3 | -20.07 | -20.07 | -18.75 | -9.94 |
| 27 | FRZ Frozen Pulse | -4.0 | -4.0 | -19.92 | -19.92 | -18.89 | -8.45 |
| 28 | ABY Solar Wind | -6.0 | **-9.6** | -16.24 | -19.84 | -18.34 | -9.24 |
| 29 | ABY Dark Matter | -6.0 | **-7.5** | -18.31 | -19.81 | -18.91 | -8.67 |
| 30 | ABY Abyssal Tide | -6.0 | **-10.2** | -15.65 | -19.85 | -18.87 | -9.06 |
| 31 | ABY Sunken Choir | -13.8 | -13.8 | -19.99 | -19.99 | -19.21 | -9.29 |
| 32 | ABY Sonar Pulse | -5.3 | **-4.1** | -20.99 | -19.79 | -17.71 | -8.61 |
| 33 | ABY Deep Strum | -8.7 | **-7.7** | -20.81 | -19.81 | -18.01 | -8.46 |
| 34 | MOV Gravity Well | -6.0 | **-9.9** | -15.90 | -19.79 | -17.94 | -8.96 |
| 35 | MOV Comet Trail | -6.0 | **-12.6** | -13.22 | -19.82 | -19.00 | -9.79 |
| 36 | MOV Tidal Pulse | -6.0 | -6.0 | -19.44 | -19.44 | -18.42 | -9.15 |
| 37 | MOV Drifting Moons | -10.3 | -10.3 | -19.49 | -19.49 | -17.28 | -8.08 |
| 38 | MOV Breathing Cloud | -9.8 | -9.8 | -20.01 | -20.01 | -17.55 | -8.98 |
| 39 | MOV Tidal Strings | -11.6 | -11.6 | -20.06 | -20.06 | -18.80 | -10.46 |
| 40 | MOV Vowel Tide | -9.7 | -9.7 | -20.07 | -20.07 | -15.45 | -7.87 |
| 41 | MOV Strange Attractor | -9.5 | **-10.5** | -18.76 | -19.76 | -16.72 | -8.87 |
| 42 | MOV Wandering Choir | -8.0 | **-9.4** | -18.42 | -19.82 | -18.49 | -8.54 |
| 43 | MOV Breathing Space | -11.9 | -11.9 | -19.31 | -19.31 | -17.90 | -8.80 |
| 44 | MOV Voice Swarm | -10.4 | -10.4 | -19.32 | -19.32 | -17.73 | -7.74 |
| 45 | MOV Binaural Orbit | -4.1 | -4.1 | -19.27 | -19.27 | -16.02 | -6.87 |
| 46 | MOV Headphone Flyby | -8.5 | -8.5 | -18.88 | -18.88 | -16.08 | -7.22 |
| 47 | EXP Breath Pad | -8.2 | -8.2 | -19.92 | -19.92 | -16.84 | -8.20 |
| 48 | EXP Swell Choir | -11.6 | -11.6 | -19.20 | -19.20 | -18.08 | -9.20 |
| 49 | EXP Wind Organ | -10.3 | -10.3 | -19.99 | -19.99 | -18.64 | -8.89 |
| 50 | EXP Pressure Glow | -11.4 | -11.4 | -19.81 | -19.81 | -18.29 | -9.10 |
| 51 | EXP Cloud Breath | -10.1 | -10.1 | -19.96 | -19.96 | -17.61 | -9.01 |
| 52 | SHM Init | -6.0 | -6.0 | -19.70 | -19.70 | -18.92 | -9.62 |
| 53 | SHM Fifth Heaven | -8.7 | -8.7 | -19.64 | -19.64 | -17.59 | -8.66 |
| 54 | SHM Reverse Cathedral | -9.7 | -9.7 | -19.97 | -19.97 | -19.16 | -8.87 |
| 55 | SHM Swell Choir | -11.6 | -11.6 | -19.76 | -19.76 | -18.45 | -8.62 |
| 56 | SHM Undertow | -8.7 | -8.7 | -20.06 | -20.06 | -18.96 | -9.06 |
| 57 | COL Init | -5.7 | -5.7 | -19.54 | -19.54 | -17.97 | -8.75 |
| 58 | COL Cosmic Choir | -6.0 | **-11.9** | -13.88 | -19.78 | -19.32 | -8.47 |
| 59 | COL Glass Resonance | -6.0 | **-12.3** | -13.46 | -19.76 | -18.88 | -9.27 |
| 60 | COL Vowel Dusk | -6.0 | **-9.8** | -16.02 | -19.82 | -18.45 | -9.36 |
| 61 | COL Singing Bowls | -13.3 | -13.3 | -19.90 | -19.90 | -18.81 | -9.55 |
| 62 | GRN Init | -6.5 | -6.5 | -19.84 | -19.84 | -19.07 | -7.93 |
| 63 | GRN Stardust Cloud | -6.7 | -6.7 | -19.74 | -19.74 | -19.11 | -8.75 |
| 64 | GRN Octave Halo | -11.0 | -11.0 | -19.58 | -19.58 | -18.35 | -8.57 |
| 65 | GRN Reverse Tides | -10.6 | -10.6 | -20.55 | -20.55 | -20.17 | -10.19 |
| 66 | GRN Glitter Rain | -11.0 | -11.0 | -19.97 | -19.97 | -18.87 | -9.01 |
| 67 | GRN Pulse Grain | -1.2 | -1.2 | -19.81 | -19.81 | -17.93 | -7.83 |
| 68 | SYM Init | -7.4 | -7.4 | -19.97 | -19.97 | -17.39 | -7.81 |
| 69 | SYM Taraf Dawn | -9.3 | -9.3 | -19.94 | -19.94 | -17.70 | -8.55 |
| 70 | SYM Glass Harp | -11.2 | -11.2 | -19.84 | -19.84 | -17.67 | -5.62 |
| 71 | SYM Dusk Strings | -8.5 | -8.5 | -20.05 | -20.05 | -18.09 | -8.56 |
| 72 | TEX Init | -6.0 | -6.0 | -20.63 | -20.63 | -19.53 | -9.33 |
| 73 | TEX Choir Veil | -7.3 | -7.3 | -19.30 | -19.30 | -18.34 | -7.81 |
| 74 | TEX Organ Memory | -4.2 | -4.2 | -20.42 | -20.42 | -19.19 | -7.63 |
| 75 | TEX Bell Garden | -9.0 | -9.0 | -19.00 | -19.00 | -18.33 | -8.09 |
| 76 | TEX Choir Steps | -8.9 | **-7.9** | -20.84 | -19.84 | -18.35 | -9.15 |
| 77 | TEX Scan Drift | -5.7 | **-7.7** | -17.81 | -19.81 | -19.15 | -8.83 |
| 78 | WTR Init | -6.0 | -6.0 | -19.66 | -19.66 | -18.87 | -9.39 |
| 79 | WTR Raindrops | -6.0 | **-9.1** | -16.75 | -19.85 | -18.72 | -10.09 |
| 80 | WTR Shoreline | -6.0 | **-8.3** | -17.52 | -19.82 | -19.04 | -8.89 |
| 81 | WTR Rain Garden | -6.0 | **-4.2** | -21.55 | -19.75 | -18.90 | -8.46 |
| 82 | WTR Cave Drips | -5.0 | **-8.7** | -16.09 | -19.79 | -18.15 | -9.17 |
| 83 | WTR Abyssal | -5.0 | **-9.1** | -15.66 | -19.76 | -18.81 | -8.85 |
| 84 | WTR Ice Lake | -7.0 | **-9.4** | -17.40 | -19.80 | -18.81 | -9.24 |
| 85 | WTR Sync Drops | -7.5 | **-8.7** | -18.65 | -19.85 | -18.62 | -9.49 |
| 86 | STR Init | -6.0 | -6.0 | -19.65 | -19.65 | -18.95 | -9.73 |
| 87 | STR Constellation | -6.0 | **-11.8** | -14.05 | -19.85 | -18.75 | -9.52 |
| 88 | STR Distant Lights | -6.0 | **-10.5** | -15.27 | -19.77 | -18.12 | -7.61 |
| 89 | STR Night Bells | -6.0 | **-10.4** | -15.39 | -19.79 | -18.83 | -8.66 |
| 90 | STR Lush Starfield | -12.2 | -12.2 | -19.85 | -19.85 | -18.77 | -9.55 |
| 91 | ARP Init | -6.0 | -6.0 | -19.59 | -19.59 | -18.76 | -9.25 |
| 92 | ARP Harp of Saturn | -4.4 | -4.4 | -19.88 | -19.88 | -19.05 | -8.22 |
| 93 | ARP Slow Strum | -12.0 | -12.0 | -19.76 | -19.76 | -17.81 | -8.96 |
| 94 | ARP Music Box | -3.0 | -3.0 | -20.05 | -20.05 | -19.30 | -8.62 |
| 95 | ARP Random Stars | -8.1 | -8.1 | -19.78 | -19.78 | -18.55 | -8.62 |
| 96 | ARP Glass Steps | -12.0 | -12.0 | -20.15 | -20.15 | -17.51 | -9.73 |
| 97 | ARP Dark Pluck | -7.9 | -7.9 | -20.10 | -20.10 | -19.05 | -8.81 |
| 98 | ARP Rain Arp | -4.1 | -4.1 | -20.03 | -20.03 | -18.09 | -8.16 |
| 99 | ARP Strings Harp | -4.4 | -4.4 | -20.05 | -20.05 | -17.97 | -8.77 |
| 100 | PLS Init | -3.6 | -3.6 | -19.78 | -19.78 | -19.14 | -9.32 |
| 101 | PLS Heartbeat Nebula | -5.3 | -5.3 | -19.92 | -19.92 | -18.73 | -9.77 |
| 102 | PLS Tape Gate | -2.8 | -2.8 | -19.84 | -19.84 | -19.07 | -7.78 |
| 103 | PLS Pluck Sequence | 1.4 | 1.4 | -19.89 | -19.89 | -18.89 | -7.20 |
| 104 | PLS Pump Horizon | -7.8 | -7.8 | -19.76 | -19.76 | -18.15 | -8.26 |
| 105 | PLS Slow Breath | -10.1 | -10.1 | -20.09 | -20.09 | -18.18 | -8.77 |
| 106 | PLS Ice Stutter | -3.8 | -3.8 | -20.07 | -20.07 | -19.04 | -8.40 |
| 107 | PLS Dub Chord | 2.7 | 2.7 | -19.88 | -19.88 | -19.32 | -4.90 |
| 108 | PLS Breathing Gate | -1.9 | **-3.0** | -18.66 | -19.76 | -18.95 | -8.52 |
| 109 | PLS Three Over Two | -3.5 | -3.5 | -20.14 | -20.14 | -17.88 | -8.37 |
| 110 | PLS Five Four Harp | -8.0 | -8.0 | -20.01 | -20.01 | -18.26 | -8.91 |
| 111 | SUB Init | -6.0 | -6.0 | -19.74 | -19.74 | -19.05 | -9.21 |
| 112 | SUB Deep Floor | -3.5 | **-2.5** | -20.82 | -19.82 | -18.81 | -8.30 |
| 113 | SUB Club Drone | -7.2 | **-6.0** | -20.97 | -19.77 | -18.72 | -9.37 |
| 114 | SUB Vinyl Night | -4.8 | -4.8 | -20.55 | -20.55 | -19.40 | -10.00 |
| 115 | SUB Pressure Wave | -8.5 | -8.5 | -20.69 | -20.69 | -18.75 | -9.25 |
| 116 | SUB Earth Choir | -9.5 | -9.5 | -19.95 | -19.95 | -17.96 | -9.11 |
| 117 | SBH Init | -6.8 | -6.8 | -19.83 | -19.83 | -19.14 | -8.65 |
| 118 | SBH Undertone Choir | -11.4 | -11.4 | -19.73 | -19.73 | -18.53 | -9.48 |
| 119 | SBH Rhythm Divider | -7.4 | -7.4 | -20.43 | -20.43 | -19.45 | -9.33 |
| 120 | FLT Init | -3.0 | -3.0 | -19.77 | -19.77 | -18.94 | -9.54 |
| 121 | FLT Comb Cathedral | -7.6 | -7.6 | -19.76 | -19.76 | -16.46 | -7.47 |
| 122 | FLT Vowel Twins | -2.1 | -2.1 | -19.12 | -19.12 | -17.95 | -7.41 |
| 123 | FLT Notch Drift | -9.8 | -9.8 | -19.96 | -19.96 | -17.44 | -8.18 |
| 124 | FLT FM Growl | -4.2 | -4.2 | -20.02 | -20.02 | -19.25 | -8.89 |
| 125 | XFM Init | -6.0 | -6.0 | -19.69 | -19.69 | -18.88 | -9.14 |
| 126 | XFM Lyra Storm | -9.8 | -9.8 | -20.22 | -20.22 | -16.95 | -8.89 |
| 127 | XFM Chain Drone | -8.6 | -8.6 | -20.07 | -20.07 | -18.78 | -8.40 |
| 128 | XFM Self Bells | -9.4 | -9.4 | -19.74 | -19.74 | -18.70 | -7.30 |
| 129 | XFM Iron Choir | -10.1 | -10.1 | -19.96 | -19.96 | -19.33 | -9.29 |
| 130 | ENV Init | -1.7 | -1.7 | -19.74 | -19.74 | -18.95 | -4.36 |
| 131 | ENV Swell Choir | -10.1 | -10.1 | -19.91 | -19.91 | -19.21 | -9.11 |
| 132 | ENV Bowed Glass | -1.2 | -1.2 | -19.44 | -19.44 | -17.26 | -6.37 |
| 133 | ENV Pluck Harp | 2.5 | 2.5 | -19.68 | -19.68 | -18.65 | -2.13 |
| 134 | ENV Breath Fade | -8.1 | -8.1 | -20.13 | -20.13 | -18.53 | -8.48 |
| 135 | MAC Init | -6.0 | -6.0 | -19.74 | -19.74 | -18.95 | -9.73 |
| 136 | MAC Dawn Ritual | -6.4 | **-7.7** | -18.53 | -19.83 | -17.20 | -8.22 |
| 137 | MAC Storm Front | -7.9 | **-9.3** | -18.42 | -19.82 | -19.22 | -9.47 |
| 138 | PRG Init | -6.9 | -6.9 | -19.64 | -19.64 | -18.98 | -8.41 |
| 139 | PRG Pop Drone | -7.9 | **-9.0** | -18.71 | -19.81 | -18.48 | -8.51 |
| 140 | PRG Minor Saga | -8.8 | -8.8 | -18.80 | -18.80 | -17.40 | -8.19 |
| 141 | PRG Circle Bells | -8.3 | **-9.4** | -18.71 | -19.81 | -18.50 | -8.39 |
| 142 | PRG Diatonic Keys | -8.0 | -8.0 | -19.01 | -19.01 | -18.18 | -7.73 |
| 143 | PRG Diatonic Minor | -9.8 | -9.8 | -19.92 | -19.92 | -18.46 | -9.04 |
| 144 | PRG Diatonic Circle | -8.0 | -8.0 | -18.86 | -18.86 | -18.11 | -7.50 |
| 145 | LOOP Init | -6.0 | -6.0 | -19.74 | -19.74 | -18.95 | -9.73 |
| 146 | LOOP Half Cloud | -7.9 | -7.9 | -19.90 | -19.90 | -16.71 | -7.98 |
| 147 | LOOP Reverse Tide | -9.2 | -9.2 | -20.04 | -20.04 | -19.00 | -8.85 |

1.54.0 (night 2026-12-01 phase 3): the BHL family, measured the same way at each program's own Horizon ("before" = the
first draft at Master -8 dB / Init -6 dB; Masters then set by target - LUFS).

| # | Program | Master dB before | after | LUFS before | after | ST max after | TP dBFS after |
|---|---|---|---|---|---|---|---|
| 148 | BHL Init | -6.0 | **-6.5** | -19.31 | -19.81 | -18.90 | -7.63 |
| 149 | BHL Slow Fall | -8.0 | -8.0 | -19.75 | -19.75 | -18.90 | -8.02 |
| 150 | BHL Accretion Disk | -8.0 | **-7.4** | -20.35 | -19.75 | -18.65 | -8.31 |
| 151 | BHL Hawking Sparks | -8.0 | **-10.7** | -17.06 | -19.76 | -19.17 | -8.87 |
| 152 | BHL White Hole | -8.0 | **-10.5** | -17.32 | -19.82 | -18.12 | -8.58 |
| 153 | BHL Spaghetti | -8.0 | **-11.2** | -16.56 | -19.76 | -18.99 | -8.98 |
| 154 | BHL Event Horizon | -8.0 | **-9.6** | -18.17 | -19.77 | -18.91 | -8.04 |
| 155 | BHL Singularity | -8.0 | **-0.8** | -26.96 | -19.76 | -19.06 | -7.82 |

## Nebula FX

Measured with fxtest `levels` (RMS 5-20 s on pink-ish noise, a drum loop and a 220 Hz sine, dB vs the input;
the FX programs are matched to unity, i.e. to bypass). Every program passes its existing rule (1.0 programs
within 3 dB of program 0 on noise, the others within 1.5 dB on every signal). **No FX program was changed.**
Closest to "off": Tape Memory (-2.4 / -2.4 / -2.7 dB vs input on all three signals) and Shimmer Halo
(-1.5 / -4.2 / -2.0): both lose some level in their character (tape roll-off, a shimmer-heavy wet); a
+2 dB Output trim on Tape Memory is a candidate to decide by ear.

```
program | dB vs input: noise drums sine | dB vs prog 0: noise drums sine | peak | CPU % (desktop, block 128, noise)
 0 Nebula Space          -0.8  -0.4  +0.1 |  +0.0  +0.0  +0.0 | 0.76 | 0.67 %
 1 Infinite Pad          +0.4  +3.1  +0.0 |  +1.1  +3.5  -0.1 | 0.86 | 0.64 %
 2 Shimmer Halo          -1.5  -4.2  -2.0 |  -0.7  -3.7  -2.1 | 0.59 | 0.62 %
 3 Frozen Hall           +0.9  +2.1  +2.7 |  +1.7  +2.5  +2.6 | 0.76 | 0.62 %
 4 Tape Memory           -2.4  -2.4  -2.7 |  -1.6  -1.9  -2.8 | 0.59 | 0.53 %
 5 Echo Drift            -1.4  -1.5  +0.9 |  -0.6  -1.0  +0.8 | 0.75 | 0.63 %
 6 Fifth Cathedral       -0.0  +1.7  -2.1 |  +0.8  +2.2  -2.3 | 0.80 | 0.62 %
 7 Dark Abyss            +0.0  +0.1  -1.6 |  +0.8  +0.6  -1.8 | 0.72 | 0.62 %
 8 DRUMS Room Glue       -0.1  -1.4  +0.6 |  +0.7  -1.0  +0.5 | 0.80 | 0.57 %
 9 DRUMS Tape Crush      -0.3  -1.3  +0.7 |  +0.5  -0.8  +0.5 | 0.73 | 0.61 %
10 DRUMS Shimmer Gate    +0.5  -1.8  +0.0 |  +1.3  -1.3  -0.1 | 0.83 | 0.60 %
11 VOX Plate             +0.3  -1.0  -0.9 |  +1.1  -0.6  -1.1 | 0.88 | 0.57 %
12 VOX Slapback          -0.3  -0.8  +0.9 |  +0.5  -0.3  +0.7 | 0.86 | 0.62 %
13 VOX Halo              +0.5  -0.7  +0.4 |  +1.3  -0.2  +0.3 | 0.86 | 0.64 %
14 SYNTH Wide Ensemble   -1.1  -1.2  +0.2 |  -0.3  -0.7  +0.0 | 0.83 | 0.57 %
15 SYNTH Dub Delay       -0.5  -0.4  +1.1 |  +0.3  +0.1  +1.0 | 0.82 | 0.65 %
16 SYNTH Frozen Pad      -1.3  +0.3  +0.4 |  -0.5  +0.7  +0.2 | 0.62 | 0.62 %
17 MASTER Subtle Air     -0.2  -1.0  -0.4 |  +0.5  -0.6  -0.6 | 0.82 | 0.59 %
18 MASTER Wide Tape      -0.6  -1.3  +0.2 |  +0.2  -0.9  +0.1 | 0.80 | 0.63 %
19 FX Infinite Freeze    -0.8  +0.6  +0.4 |  -0.0  +1.1  +0.3 | 0.64 | 0.64 %
20 FX Evolving Drift     -1.7  +0.5  -1.1 |  -0.9  +0.9  -1.2 | 0.76 | 0.67 %
21 DRUMS Grain Scatter   -0.1  -1.6  +1.5 |  +0.7  -1.2  +1.3 | 0.88 | 0.59 %
22 VOX Grain Choir       +0.0  -1.5  +0.8 |  +0.8  -1.0  +0.6 | 0.78 | 0.65 %
23 SYNTH Grain Cloud     -0.9  +0.7  -0.9 |  -0.2  +1.1  -1.0 | 0.72 | 0.65 %
24 FX Reverse Grains     -1.2  -1.1  +0.8 |  -0.5  -0.6  +0.6 | 0.72 | 0.66 %
25 SYNTH Breathing Grains  -0.8  +0.6  -0.6 |  -0.0  +1.0  -0.7 | 0.81 | 0.70 %
26 VOX Drifting Grains   -0.2  -1.9  +0.6 |  +0.6  -1.5  +0.5 | 0.85 | 0.67 %
27 FX Grain Tides        -1.0  -0.3  +1.0 |  -0.2  +0.2  +0.9 | 0.79 | 0.66 %
28 DRUMS Ringing Strings  +0.3  -1.0  -0.3 |  +1.0  -0.6  -0.4 | 0.88 | 0.71 %
29 VOX String Halo       +0.4  -1.4  -1.2 |  +1.2  -0.9  -1.3 | 0.84 | 0.71 %
30 SYNTH Sympathy        -1.0  +0.0  +0.5 |  -0.2  +0.5  +0.4 | 0.78 | 0.74 %
31 SYNTH Reverse Halo    -0.9  +0.9  -0.1 |  -0.1  +1.4  -0.3 | 0.87 | 0.74 %
32 VOX Ducked Bloom      +0.6  -1.8  +0.1 |  +1.3  -1.3  +0.0 | 0.91 | 0.63 %
33 FX Chaos Orbit        -1.0  +0.8  -0.3 |  -0.3  +1.2  -0.4 | 0.82 | 0.64 %
34 SYNTH Macro Space     -0.7  -0.3  -1.3 |  +0.0  +0.2  -1.4 | 0.76 | 0.63 %
35 worst (Lush High)    +11.2  +4.7  +4.8 | +11.9  +5.2  +4.6 | 0.96 | 0.75 %
36 worst (Eco)          +11.2  +4.6  +4.3 | +12.0  +5.0  +4.1 | 0.97 | 0.56 %
```

1.68.0 (plan 2026-12-04 "Distopia", phase 4): the DST family, measured the same way (loudtest, 3-note chord,
30 s from 8 s; Masters set by target - LUFS while tuning).

| # | Program | Master dB | LUFS | ST max | TP dBFS |
|---|---|---|---|---|---|
| 168 | DST Colony Brass | -7.9 | -19.82 | -18.75 | -8.66 |
| 169 | DST Neon Tower | -8.0 | -19.80 | -18.72 | -8.95 |
| 170 | DST Pyramid Hall | -10.7 | -19.80 | -18.71 | -8.31 |
| 171 | DST Last Sunrise | -7.9 | -19.85 | -18.55 | -9.67 |
| 172 | DST Skyline | -7.9 | -19.83 | -19.14 | -8.34 |
| 173 | DST Deep Sector | -7.0 | -19.79 | -18.60 | -7.98 |
| 174 | DST Acid Sky | -8.4 | -19.81 | -18.85 | -8.81 |
| 175 | DST Rooftop Rain | -7.7 | -19.76 | -18.70 | -8.69 |
| 176 | DST Frozen Rain | -7.4 | -19.74 | -18.57 | -8.81 |
| 177 | DST Night Flyby | -8.0 | -19.84 | -18.87 | -8.75 |
| 178 | DST Neon Market | -7.4 | -19.76 | -18.60 | -8.75 |
| 179 | DST Refinery Flame | -7.6 | -19.84 | -18.63 | -8.84 |

1.70.0: the SKY family, measured the same way.

| # | Program | Master dB | LUFS | ST max | TP dBFS |
|---|---|---|---|---|---|
| 180 | SKY Endless Rise | -2.1 | -19.78 | -18.29 | -7.80 |
| 181 | SKY Endless Fall | -1.1 | -19.77 | -18.31 | -8.07 |
| 182 | SKY Shepard Stairs | -1.9 | -19.82 | -18.41 | -8.67 |
| 183 | SKY Satellite | -6.8 | -19.81 | -18.26 | -8.17 |
| 184 | SKY Night Orbit | -5.8 | -19.84 | -18.30 | -8.33 |
| 185 | SKY Tide Swell | -6.5 | -19.78 | -16.89 | -6.75 |
| 186 | SKY Long Tide | -8.0 | -19.81 | -18.33 | -9.44 |
| 187 | SKY Ascension | -5.4 | -19.75 | -18.22 | -8.20 |

1.71.0: the DST family as the instrument alone (no CITY, no WATER), measured the same way. The seven unchanged voices
kept their Masters (within 0.1 LU of 1.70).

| # | Program | Master dB | LUFS | ST max | TP dBFS |
|---|---|---|---|---|---|
| 168 | DST Colony Brass | -7.9 | -19.88 | -18.79 | -8.53 |
| 169 | DST Neon Tower | -8.0 | -19.82 | -18.73 | -9.05 |
| 170 | DST Pyramid Hall | -10.7 | -19.82 | -18.72 | -8.37 |
| 171 | DST Last Sunrise | -7.9 | -19.86 | -18.56 | -9.67 |
| 172 | DST Skyline | -7.9 | -19.86 | -19.16 | -8.50 |
| 173 | DST Deep Sector | -7.0 | -19.81 | -18.62 | -7.95 |
| 174 | DST Acid Sky | -8.4 | -19.83 | -18.86 | -9.02 |
| 175 | DST Soft Horns | -6.7 | -19.79 | -18.51 | -8.90 |
| 176 | DST Frozen Glass | -7.4 | -19.81 | -18.63 | -8.65 |
| 177 | DST Midnight Reed | -6.9 | -19.76 | -19.18 | -8.93 |
| 178 | DST Ghost Voices | -11.7 | -19.80 | -18.34 | -8.00 |
| 179 | DST Polar Bells | -8.0 | -19.73 | -18.90 | -2.78 |
| 180 | DST Memory Strings | -9.1 | -19.83 | -19.19 | -8.34 |
| 181 | DST Final Flight | -8.3 | -19.79 | -18.80 | -7.02 |
| 182 | DST Cathedral Voices | -11.3 | -19.79 | -19.50 | -9.81 |

SKY moved to 183-190 (levels unchanged).

1.78.0: the NOR family, measured the same way (30 s, from 8 s). The struck sounds (Glass Chimes, Far Bells, Night Keys)
die away while the chord is held, so their 8-30 s figures mean nothing: they are matched by the ST max of the strike
(`secs=8 from=0 pre=3`, about -18.8), given in their row. Alley Sax sits about 1 LU above the family (-18.7 LUFS) so that
its held-chord RMS stays within 1.5 dB of Init (graintest; the band-pass voice has little low end).

| # | Program | Master dB | LUFS | ST max | TP dBFS |
|---|---|---|---|---|---|
| 191 | NOR Wet Asphalt | -8.9 | -19.83 | -19.29 | -9.12 |
| 192 | NOR Rooftop Vigil | -8.5 | -19.78 | -18.93 | -8.49 |
| 193 | NOR Slow Descent | -0.8 | -19.75 | -19.20 | -7.73 |
| 194 | NOR Last Ember | -0.3 | -20.07 | -19.64 | -8.56 |
| 195 | NOR Glass Chimes | 2.3 | (struck) -21.80 | -18.84 | -8.73 |
| 196 | NOR Far Bells | 1.9 | (struck) -21.38 | -18.56 | -7.12 |
| 197 | NOR Alley Sax | 4.4 | -18.73 | -18.18 | -8.15 |
| 198 | NOR Night Keys | 4.8 | (struck) -21.68 | -18.83 | -5.26 |
| 199 | NOR Undercity | -3.3 | -19.76 | -19.16 | -8.54 |
| 200 | NOR Night Engine | -6.3 | -19.84 | -18.37 | -8.55 |
