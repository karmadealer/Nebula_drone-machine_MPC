// progmap.h - Nebula factory programs by name across versions (1.48).
//
// 1.48 lists the programs in sound families (src/NebulaSetup.h, kProgOrder); 1.47 and older listed
// them in the order they were added. Harnesses written against the old numbers call
// nebProg(effect, oldNumber): the number in this DLL of the program that was oldNumber in 1.47
// (found by name; the renamed ones through kRenamed148). With a 1.47 DLL it returns oldNumber.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once
#include <cstring>
#include "mpc_vst2_abi.h"

static const char* const kProg147[148] = {
    "Init Nebula", "Soft Glow", "Faded Memory", "Shimmer Halo",
    "COS Deep Space Drone", "COS Event Horizon", "COS Cosmic Choir", "DRM Orbit Pad",
    "DRM Glass Nebula", "DRM Stardust Pluck", "MEL Lost Signal", "MEL Faded Postcard",
    "MEL Old Observatory", "ABY Solar Wind", "ABY Dark Matter", "ABY Abyssal Tide",
    "FRZ Frozen Moon", "FRZ Ice Cathedral", "FRZ Still Aurora", "MOV Gravity Well",
    "MOV Comet Trail", "MOV Tidal Pulse", "STR Constellation", "STR Distant Lights",
    "STR Night Bells", "COL Cosmic Choir", "COL Glass Resonance", "COL Vowel Dusk",
    "COS Lush Horizon", "DRM Velvet Sky", "MEL Rainy Window", "ABY Sunken Choir",
    "FRZ Glacier Hymn", "MOV Drifting Moons", "STR Lush Starfield", "COL Singing Bowls",
    "EXP Breath Pad", "EXP Swell Choir", "EXP Wind Organ", "EXP Pressure Glow",
    "GRN Stardust Cloud", "GRN Octave Halo", "GRN Reverse Tides", "GRN Glitter Rain",
    "SYM Taraf Dawn", "SYM Glass Harp", "SYM Dusk Strings", "MOV Breathing Cloud",
    "MOV Tidal Strings", "EXP Cloud Breath", "TEX Choir Veil", "TEX Organ Memory",
    "TEX Bell Garden", "WTR Raindrops", "WTR Shoreline", "WTR Rain Garden",
    "WTR Cave Drips", "WTR Abyssal", "WTR Ice Lake", "GRN Init",
    "SYM Init", "TEX Init", "WTR Init", "COL Init",
    "STR Init", "PLS Init", "ARP Init", "SUB Init",
    "PLS Heartbeat Nebula", "PLS Tape Gate", "PLS Pluck Sequence", "PLS Pump Horizon",
    "PLS Slow Breath", "PLS Ice Stutter", "PLS Dub Chord", "ARP Harp of Saturn",
    "ARP Slow Strum", "ARP Music Box", "ARP Random Stars", "ARP Glass Steps",
    "ARP Dark Pluck", "ARP Rain Arp", "ARP Strings Harp", "SUB Deep Floor",
    "SUB Club Drone", "SUB Vinyl Night", "SUB Pressure Wave", "SUB Earth Choir",
    "COS Pulsar", "COS Quasar Arp", "DRM Lullaby Arp", "DRM Pulse Clouds",
    "MEL Broken Radio", "MEL Strummed Letter", "ABY Sonar Pulse", "ABY Deep Strum",
    "FRZ Crystal Arp", "FRZ Frozen Pulse", "GRN Pulse Grain", "TEX Choir Steps",
    "FLT Init", "FLT Comb Cathedral", "FLT Vowel Twins", "FLT Notch Drift",
    "FLT FM Growl", "SHM Init", "SHM Fifth Heaven", "SHM Reverse Cathedral",
    "SHM Swell Choir", "SHM Undertow", "SBH Init", "SBH Undertone Choir",
    "SBH Rhythm Divider", "PLY Three Over Two", "PLY Five Four Harp", "XFM Init",
    "XFM Lyra Storm", "XFM Chain Drone", "XFM Self Bells", "XFM Iron Choir",
    "ENV Init", "ENV Swell Choir", "ENV Bowed Glass", "ENV Pluck Harp",
    "ENV Breath Fade", "WTR Sync Drops", "MOV Vowel Tide", "TEX Scan Drift",
    "PLS Breathing Gate", "MOV Strange Attractor", "MOV Wandering Choir", "MOV Breathing Space",
    "MOV Voice Swarm", "MAC Init", "MAC Dawn Ritual", "MAC Storm Front",
    "PRG Init", "PRG Pop Drone", "PRG Minor Saga", "PRG Circle Bells",
    "LOOP Init", "LOOP Half Cloud", "LOOP Reverse Tide", "MOV Binaural Orbit",
    "MOV Headphone Flyby", "PRG Diatonic Keys", "PRG Diatonic Minor", "PRG Diatonic Circle",
};
static const struct { const char* from; const char* to; } kRenamed148[] = {
    {"Init Nebula", "Start Here"}, {"Soft Glow", "NEB Soft Glow"}, {"Faded Memory", "NEB Faded Memory"},
    {"Shimmer Halo", "NEB Shimmer Halo"}, {"PLY Three Over Two", "PLS Three Over Two"},
    {"PLY Five Four Harp", "PLS Five Four Harp"},
};

// Number of the program called name in e (-1 = none).
inline int nebProgByName(AEffect* e, const char* name)
{
    for (int p = 0; p < e->numPrograms; ++p)
    {
        char b[256] = {};
        e->dispatcher(e, effGetProgramNameIndexed, p, 0, b, 0);
        if (std::strcmp(b, name) == 0) return p;
    }
    return -1;
}

// Number in e of the program that was number legacy in 1.47 (legacy itself past the 1.47 list).
inline int nebProg(AEffect* e, int legacy)
{
    if (legacy < 0 || legacy >= 148) return legacy;
    int p = nebProgByName(e, kProg147[legacy]);
    if (p >= 0) return p;
    for (const auto& r : kRenamed148)
        if (std::strcmp(r.from, kProg147[legacy]) == 0) { p = nebProgByName(e, r.to); break; }
    return p >= 0 ? p : legacy;
}
