// Nebula - constructor (every parameter in addParam() order, the factory programs) and MUTATE.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header:
// Nebula.cpp includes it after the class definition. Moved verbatim in 1.12.4 (Phase 12).
#pragma once

inline Nebula::Nebula(Nebula* top) : mpc::Plugin(makeInfo()), looper_(true, top ? nullptr : &Nebula::bedJob, this), inner_(top != nullptr), top_(top ? top : this)
{
    using namespace mpc;
    // 1.20: list Content/Textures/*.wav first (names only; the audio is loaded in prepare()): the
    // TEX programs below pick their texture by file name, the Texture choices are the file names.
    texBank_.scan(mpc::contentPath("Textures"));
    // 1.22: the Water bed recording (Content/Water/water_bed.wav; missing -> the Hiss bed plays).
    water_.loadBed(mpc::contentPath("Water/water_bed.wav"));
    // 1.52: the Rain scene's recorded rain (Content/Water/rain_bed.wav, CC0; missing -> the 1.51 patter).
    water_.loadRain(mpc::contentPath("Water/rain_bed.wav"));
    const std::vector<std::string> waves = {"Sine", "Triangle", "Saw", "Square"};
    addParam(floatParam ("vol",       "Master",      -40.0f, 6.0f, -6.0f, "dB", 1));
    addParam(choiceParam("osc1wave",  "Osc1 Wave",   waves, 2));
    addParam(logParam   ("atk",       "Amp Attack",  1.0f, 20000.0f, 2500.0f, "ms", 0));
    addParam(logParam   ("rel",       "Amp Release", 10.0f, 30000.0f, 6000.0f, "ms", 0));
    addParam(logParam   ("cutoff",    "Cutoff",      40.0f, 18000.0f, 2200.0f, "Hz", 0));
    addParam(floatParam ("reso",      "Resonance",   0.0f, 90.0f, 15.0f, "%", 0));

    addParam(floatParam ("osc1morph", "Osc1 Morph",  0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("osc1lvl",   "Osc1 Level",  0.0f, 100.0f, 75.0f, "%", 0));
    addParam(intParam   ("osc1oct",   "Osc1 Oct",    -2, 2, 0));
    addParam(intParam   ("osc1semi",  "Osc1 Semi",   -12, 12, 0, "st"));
    addParam(floatParam ("osc1fine",  "Osc1 Fine",   -50.0f, 50.0f, 0.0f, "ct", 0));
    addParam(floatParam ("osc1pan",   "Osc1 Pan",    -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("osc2wave",  "Osc2 Wave",   waves, 1));
    addParam(floatParam ("osc2morph", "Osc2 Morph",  0.0f, 100.0f, 40.0f, "%", 0));
    addParam(floatParam ("osc2lvl",   "Osc2 Level",  0.0f, 100.0f, 50.0f, "%", 0));
    addParam(intParam   ("osc2oct",   "Osc2 Oct",    -2, 2, 0));
    addParam(intParam   ("osc2semi",  "Osc2 Semi",   -12, 12, 7, "st"));
    addParam(floatParam ("osc2fine",  "Osc2 Fine",   -50.0f, 50.0f, 4.0f, "ct", 0));
    addParam(floatParam ("osc2pan",   "Osc2 Pan",    -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(intParam   ("unison",    "Unison",      1, kMaxUni, 3));
    addParam(floatParam ("detune",    "Detune",      0.0f, 50.0f, 12.0f, "ct", 1));
    addParam(floatParam ("spread",    "Spread",      0.0f, 100.0f, 70.0f, "%", 0));
    addParam(floatParam ("sublvl",    "Sub Level",   0.0f, 100.0f, 20.0f, "%", 0));
    addParam(floatParam ("noiselvl",  "Noise Level", 0.0f, 100.0f, 6.0f, "%", 0));
    addParam(logParam   ("noisetone", "Noise Tone",  200.0f, 8000.0f, 2500.0f, "Hz", 0));
    addParam(floatParam ("air",       "Air",         0.0f, 100.0f, 35.0f, "%", 0));
    addParam(floatParam ("drift",     "Drift",       0.0f, 100.0f, 30.0f, "%", 0));
    addParam(floatParam ("wow",       "Wow",         0.0f, 100.0f, 12.0f, "%", 0));
    addParam(choiceParam("holdmode",  "Hold Mode",   {"Normal", "Latch", "Drone", "Layer"}, kModeDrone));
    addParam(boolParam  ("hold",      "HOLD",        false));
    addParam(boolParam  ("relbtn",    "RELEASE",     false));
    addParam(logParam   ("holdfade",  "Hold Fade",   100.0f, 30000.0f, 8000.0f, "ms", 0));
    addParam(logParam   ("lowcut",    "Low Cut",     20.0f, 200.0f, 40.0f, "Hz", 0));
    addParam(logParam   ("lforate",   "LFO Rate",    0.01f, 2.0f, 0.07f, "Hz", 2));
    addParam(floatParam ("lfodepth",  "LFO Depth",   0.0f, 100.0f, 25.0f, "%", 0));
    addParam(floatParam ("drive",     "Tape Drive",  0.0f, 100.0f, 15.0f, "%", 0));
    addParam(floatParam ("ensmix",    "Ensemble",    0.0f, 100.0f, 35.0f, "%", 0));
    addParam(floatParam ("ensdepth",  "Ens Depth",   0.0f, 100.0f, 50.0f, "%", 0));
    addParam(boolParam  ("dlysync",   "Dly Sync",    true));
    addParam(choiceParam("dlydiv",    "Dly Div",     divisionNames(), 12));
    addParam(logParam   ("dlytime",   "Dly Time",    20.0f, 2000.0f, 450.0f, "ms", 0));
    addParam(floatParam ("dlyfb",     "Dly Feedbk",  0.0f, 95.0f, 40.0f, "%", 0));
    addParam(logParam   ("dlytone",   "Dly Tone",    500.0f, 12000.0f, 3500.0f, "Hz", 0));
    addParam(floatParam ("dlymix",    "Dly Mix",     0.0f, 100.0f, 18.0f, "%", 0));
    addParam(floatParam ("revsize",   "Rev Size",    0.0f, 100.0f, 70.0f, "%", 0));
    addParam(floatParam ("revpre",    "Pre-Delay",   0.0f, 250.0f, 40.0f, "ms", 0));
    addParam(floatParam ("revdamp",   "Damping",     0.0f, 100.0f, 40.0f, "%", 0));
    addParam(floatParam ("bloom",     "Bloom",       0.0f, 100.0f, 50.0f, "%", 0));
    addParam(floatParam ("shimmer",   "Shimmer",     0.0f, 100.0f, 15.0f, "%", 0));
    addParam(floatParam ("revmix",    "Rev Mix",     0.0f, 100.0f, 45.0f, "%", 0));
    addParam(boolParam  ("freeze",    "Freeze",      false));
    addParam(intParam   ("voices",    "Voices",      2, kMaxVoices, 8));
    // Phase 2
    addParam(floatParam ("evospeed",  "Evo Speed",   0.0f, 100.0f, 40.0f, "%", 0));
    addParam(floatParam ("evodepth",  "Evo Depth",   0.0f, 100.0f, 30.0f, "%", 0));
    addParam(floatParam ("evorand",   "Randomness",  0.0f, 100.0f, 50.0f, "%", 0));
    addParam(floatParam ("harmstab",  "Stability",   0.0f, 100.0f, 75.0f, "%", 0));
    addParam(floatParam ("movement",  "Movement",    0.0f, 100.0f, 40.0f, "%", 0));
    addParam(boolParam  ("evofreeze", "Evo Freeze",  false));
    addParam(boolParam  ("orbit",     "Orbit",       false));
    addParam(choiceParam("orbitlen",  "Orbit Len",   {"4 bars", "8 bars", "12 bars", "16 bars",
                                                      "24 bars", "32 bars", "48 bars", "64 bars"}, 3));
    addParam(boolParam  ("capture",   "CAPTURE",     false));
    addParam(boolParam  ("recall",    "RECALL",      false));
    addParam(boolParam  ("reevolve",  "RE-EVOLVE",   false));
    addParam(floatParam ("variation", "Variation",   0.0f, 100.0f, 50.0f, "%", 0));
    // Phase 3
    addParam(choiceParam("dronevox",  "Drone Voices", {"Off", "5th", "Oct", "5th+Oct", "Sus2", "Sus4",
                                                       "Oct down", "Minor", "m7", "min9", "maj7",
                                                       "add9", "Quartal"}, 0));
    addParam(choiceParam("voicing",   "Voicing",     {"Close", "Open", "Wide"}, 0));
    addParam(intParam   ("chordoct",  "Chord Oct",   -1, 1, 0));
    addParam(floatParam ("chordlvl",  "Chord Level", 0.0f, 100.0f, 60.0f, "%", 0));
    addParam(choiceParam("root",      "Root",        {"C", "C#", "D", "D#", "E", "F", "F#", "G",
                                                      "G#", "A", "A#", "B"}, 0));
    addParam(choiceParam("scale",     "Scale",       {"Free", "Minor", "Dorian", "Phrygian",
                                                      "Lydian", "Min Pent"}, 0));
    addParam(floatParam ("harmdrift", "Harm Drift",  0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("tuning",    "Tuning",      {"Equal", "Just", "Cosmic"}, 0));
    addParam(choiceParam("planet",    "Planet",      {"Earth Yr", "Earth Dy", "Moon", "Platonic",
                                                      "Mercury", "Venus", "Mars", "Jupiter",
                                                      "Saturn", "Uranus", "Neptune", "Pluto"}, 0));
    // Phase 4
    addParam(floatParam ("drone",     "Drone",       0.0f, 100.0f, 50.0f, "%", 0));
    addParam(floatParam ("space",     "Space",       0.0f, 100.0f, 50.0f, "%", 0));
    addParam(floatParam ("dream",     "Dream",       0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("memory",    "Memory",      0.0f, 100.0f, 0.0f, "%", 0));
    // Phase 5 (all neutral at default: slots Off, Gravity 0, no pass until triggered)
    const std::vector<std::string> shapes = {"Sine", "Triangle", "Saw", "Square", "S&H", "Smooth"};
    const float lfoRates[Move::kLfos] = {0.1f, 0.03f, 0.008f, 0.25f};
    const int lfoShapes[Move::kLfos] = {0, 1, 5, 0};
    for (int i = 0; i < Move::kLfos; ++i)
    {
        const std::string n = std::to_string(i + 1);
        addParam(choiceParam(("lfo" + n + "shape").c_str(), ("LFO" + n + " Shape").c_str(), shapes, lfoShapes[i]));
        addParam(logParam(("lfo" + n + "rate").c_str(), ("LFO" + n + " Rate").c_str(), 0.002f, 5.0f, lfoRates[i], "Hz", 3));
    }
    const std::vector<std::string> srcs = {"Off", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Grav 1", "Grav 2", "Grav 3",
                                           "Chaos", "Walk", "Follow", "Vox LFO",    // 1.37: appended
                                           "XY X", "XY Y",                          // 1.57: appended (the XY pad)
                                           "Steps",                                 // 1.61: appended (step sequence)
                                           "Tide"};                                 // 1.64: appended (the slow tide)
    const std::vector<std::string> dsts = {"Off", "Pitch", "Detune", "Cutoff", "Reso", "Layer", "Pan",
                                           "Width", "Rev Send", "Dly Fdbk", "Shimmer",
                                           // 1.19: appended (Move::kGrainMix ...); value text <= 8 chars
                                           "Grn Mix", "Grn Size", "Grn Dens", "Grn Spry",
                                           "Str Mix", "Str Dcy", "Str Brt",
                                           // 1.36: appended (Move::kVowel ...)
                                           "Vowel", "Fmt Mix", "Reso Mix", "Tex Mix", "Tex Scan",
                                           "Wtr Lvl", "Pulse", "Strum",
                                           // 1.53: appended (Move::kHorizon)
                                           "Horizon",
                                           // 1.55: appended (Move::kXfm ...)
                                           "Cross FM", "XFM Tone", "Sub1 Lvl", "Sub2 Lvl", "Sub Div",
                                           "Amp Sus", "Atk Crv", "Rel Crv", "Flt Mode", "F2 Mode",
                                           "F2 Ofs", "Flt FM", "Shm Blnd", "Shm Mode",
                                           // 1.68: appended (Move::kPower ...; POWER was already 41 in Express)
                                           "POWER", "Amp Atk", "Amp Rel", "FEnv Atk", "Drive",
                                           "City Lvl", "Evt Rate", "Distance",
                                           // 1.69: appended (Move::kCosLvlD ...): the Cosmos
                                           "Cos Lvl", "Whistler", "Mag Chor", "Pulsar", "Cos Hiss",
                                           "Static", "Cos Tone",
                                           // 1.76: appended (Move::kVolume)
                                           "Volume"};
    for (int i = 0; i < Move::kSlots; ++i)
    {
        const std::string n = std::to_string(i + 1);
        addParam(choiceParam(("m" + n + "src").c_str(), ("Mod" + n + " Src").c_str(), srcs, 0));
        addParam(choiceParam(("m" + n + "dst").c_str(), ("Mod" + n + " Dest").c_str(), dsts, 0));
        addParam(floatParam(("m" + n + "amt").c_str(), ("Mod" + n + " Depth").c_str(), -100.0f, 100.0f, 0.0f, "%", 0));
    }
    addParam(floatParam ("gravity",   "Gravity",     0.0f, 100.0f, 0.0f, "%", 0));
    addParam(logParam   ("gravrate",  "Grav Period", 5.0f, 300.0f, 40.0f, "s", 0));
    addParam(boolParam  ("flyby",     "FLYBY",       false));
    addParam(floatParam ("flyspeed",  "Fly Speed",   0.0f, 100.0f, 40.0f, "%", 0));
    addParam(floatParam ("flydist",   "Fly Dist",    0.0f, 100.0f, 40.0f, "%", 0));
    addParam(choiceParam("flydir",    "Fly Dir",     {"L>R", "R>L", "Altern", "Random"}, 0));
    addParam(choiceParam("flysrc",    "Fly Source",  {"Button", "Note", "Both"}, 0));
    addParam(intParam   ("flynote",   "Fly Note",    0, 127, 36));
    // Phase 6 (CONSTELL off by default: nothing changes until it is switched on)
    addParam(boolParam  ("staron",    "CONSTELL",    false));
    addParam(floatParam ("starlvl",   "Star Level",  0.0f, 100.0f, 50.0f, "%", 0));
    addParam(floatParam ("stardens",  "Star Density", 0.0f, 100.0f, 35.0f, "%", 0));
    addParam(logParam   ("starlen",   "Star Length", 0.2f, 12.0f, 3.0f, "s", 1));
    addParam(choiceParam("starsync",  "Star Sync",   {"Free", "Sync"}, 1));
    addParam(choiceParam("stardiv",   "Star Div",    divisionNames(), 13));
    addParam(logParam   ("starrate",  "Star Rate",   0.25f, 30.0f, 2.0f, "s", 1));
    addParam(choiceParam("starmode",  "Star Notes",  {"Scale", "Chord"}, 0));
    addParam(intParam   ("starrange", "Star Range",  1, 4, 2));
    addParam(intParam   ("staroct",   "Star Oct",    -2, 2, 0));
    addParam(floatParam ("startone",  "Star Tone",   0.0f, 100.0f, 35.0f, "%", 0));
    addParam(floatParam ("starwidth", "Star Width",  0.0f, 100.0f, 60.0f, "%", 0));
    // 1.7 Express: pad pressure and mod wheel as performance modulation sources.
    // 1.65: their lists end with POWER (index 41): one gesture that opens the cutoff and raises level, detune, drive
    // and ensemble. 1.68: the same list as the mod slots and macros (POWER stays 41, the 1.68 destinations follow).
    const std::vector<std::string>& exDsts = dsts;
    addParam(choiceParam("prsdst1",   "Press Dest 1", exDsts, Move::kCutoff));
    addParam(floatParam ("prsamt1",   "Press Amt 1", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("prsdst2",   "Press Dest 2", exDsts, Move::kRevSend));
    addParam(floatParam ("prsamt2",   "Press Amt 2", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("whldst1",   "Wheel Dest 1", exDsts, Move::kShimmer));
    addParam(floatParam ("whlamt1",   "Wheel Amt 1", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("whldst2",   "Wheel Dest 2", exDsts, Move::kWidth));
    addParam(floatParam ("whlamt2",   "Wheel Amt 2", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(logParam   ("prsglide",  "Press Glide", 10.0f, 3000.0f, 120.0f, "ms", 0));
    addParam(choiceParam("prscurve",  "Press Curve", {"Soft", "Linear", "Hard"}, 1));
    // 1.8 Premium space.
    addParam(choiceParam("revmode",   "Rev Mode",    {"Classic", "Lush", "Vast"}, 0));   // 1.66: + Vast
    addParam(choiceParam("shimint",   "Shim Intvl",  {"+12 st", "+7 st", "+19 st", "-12 st"}, 0));
    // 1.9 Quality (appended; default Normal).
    addParam(choiceParam("quality",   "Quality",     {"Eco", "Normal", "High"}, kQNormal));
    // 1.10 Colour (appended; both mixes 0 = off).
    addParam(floatParam ("vowel",     "Vowel",       0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("vowelmove", "Vowel Move",  0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("fmtshift",  "Fmt Shift",   -12.0f, 12.0f, 0.0f, "st", 1));
    addParam(floatParam ("fmtmix",    "Formant Mix", 0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("resomix",   "Reso Mix",    0.0f, 100.0f, 0.0f, "%", 0));
    addParam(logParam   ("resodecay", "Reso Decay",  0.2f, 12.0f, 3.0f, "s", 1));
    addParam(floatParam ("resobright","Reso Bright", 0.0f, 100.0f, 50.0f, "%", 0));
    // 1.11 Mutate (appended; nothing changes until MUTATE is pressed).
    addParam(boolParam  ("mutate",    "MUTATE",      false));
    addParam(floatParam ("mutamt",    "Mutate Amt",  0.0f, 100.0f, 40.0f, "%", 0));
    addParam(boolParam  ("mutharm",   "Mutate Harm", false));
    // 1.12 reserved parameters (former output meter, see the enum): not automatable, unused.
    static const char* const kMeterIds[2][2] = { { "outl", "Out L" }, { "outr", "Out R" } };
    for (const auto& m : kMeterIds)
    {
        mpc::Param mp = floatParam(m[0], m[1], -60.0f, 0.0f, -60.0f, "dB", 1);
        mp.automatable = false;
        addParam(mp);
    }

    // 1.13 tempo sync (appended; Sync Off = the free-running 1.12 behaviour, bit-exact).
    const std::vector<std::string> lfoDivs = {"1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D",
                                              "1/2T", "1/2", "1/2D", "1/1", "2/1", "4/1", "8/1", "16/1"};
    for (int i = 0; i < Move::kLfos; ++i)
    {
        const std::string n = std::to_string(i + 1);
        addParam(boolParam(("lfo" + n + "sync").c_str(), ("LFO" + n + " Sync").c_str(), false));
        addParam(choiceParam(("lfo" + n + "div").c_str(), ("LFO" + n + " Div").c_str(), lfoDivs, kLfoDivDef));
    }
    addParam(boolParam  ("orbsync",   "Orbit Sync",  false));
    addParam(choiceParam("orbdiv",    "Orbit Div",   {"1 bar", "2 bars", "3 bars", "4 bars", "6 bars",
                                                      "8 bars", "12 bars", "16 bars"}, kOrbDivDef));

    WavetableSine::lookup(0.0f);   // build the shared sine table here, not on the audio thread

    // Programs: defaults plus overrides. Program 0 and 1 keep their Phase 0 names.
    prog("Init Nebula", {});
    prog("Soft Glow", {{kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Morph, 0},
                       {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 8},
                       {kCutoff, 1500}, {kAttack, 4000}, {kRelease, 9000}, {kAir, 50},
                       {kDrift, 20}, {kWow, 5}, {kDlyMix, 12}, {kRevSize, 80}, {kRevMix, 55},
                       {kShimmer, 30}, {kBloom, 70}, {kEvoSpeed, 30}, {kEvoDepth, 25},
                       {kRandomness, 35}, {kStability, 90}, {kMovement, 50}});
    prog("Faded Memory", {{kMaster, -7.7f}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Morph, 0}, {kOsc2Oct, -1},
                          {kOsc2Semi, 0}, {kOsc2Fine, -6}, {kOsc2Level, 45}, {kUnison, 4},
                          {kDetune, 18}, {kSubLevel, 35}, {kNoiseLevel, 14}, {kNoiseTone, 900},
                          {kAir, 0}, {kDrift, 55}, {kWow, 45}, {kCutoff, 900}, {kReso, 25},
                          {kLfoRate, 0.04f}, {kLfoDepth, 35}, {kDrive, 45}, {kEnsMix, 55},
                          {kDlyDiv, 13}, {kDlyFb, 55}, {kDlyTone, 1800}, {kDlyMix, 25},
                          {kRevSize, 60}, {kRevDamp, 75}, {kBloom, 40}, {kShimmer, 0},
                          {kRevMix, 40}, {kLowCut, 30}, {kEvoSpeed, 35},
                          {kEvoDepth, 45}, {kRandomness, 65}, {kStability, 55}, {kMovement, 35}});
    prog("Shimmer Halo", {{kMaster, -9.9f}, {kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 1}, {kOsc2Morph, 0},
                          {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 7},
                          {kDetune, 10}, {kSpread, 100}, {kSubLevel, 10}, {kNoiseLevel, 10},
                          {kNoiseTone, 6000}, {kAir, 70}, {kDrift, 25}, {kWow, 8},
                          {kCutoff, 5000}, {kReso, 10}, {kAttack, 6000}, {kRelease, 15000},
                          {kLowCut, 120}, {kDrive, 5}, {kEnsMix, 40}, {kDlyDiv, 9},
                          {kDlyFb, 55}, {kDlyTone, 6000}, {kDlyMix, 22}, {kRevSize, 95},
                          {kRevPre, 120}, {kRevDamp, 20}, {kBloom, 90}, {kShimmer, 55},
                          {kRevMix, 60}, {kVoices, 6}, {kEvoSpeed, 25},
                          {kEvoDepth, 35}, {kRandomness, 40}, {kStability, 85}, {kMovement, 75}});

    // Phase 4 factory programs, 3 per family. Tags: COS Cosmic, DRM Dream, MEL Melancholy,
    // ABY Abyss, FRZ Frozen (names <= 24 characters, the VST2 limit). Appended after the
    // Phase 1 programs so program numbers saved in old projects keep their meaning.
    // Choice indices: Drone Voices 0 Off 1 5th 2 Oct 3 5th+Oct 4 Sus2 5 Sus4 6 Oct down 7 Minor
    // 8 m7 9 min9 10 maj7 11 add9 12 Quartal; Scale 0 Free 1 Minor 2 Dorian 3 Phrygian 4 Lydian
    // 5 Min Pent; Tuning 0 Equal 1 Just 2 Cosmic; Root 0 = C .. 9 = A.
    prog("COS Deep Space Drone", {{kMaster, -12.7f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, -1},
                          {kOsc2Semi, 0}, {kOsc2Level, 45}, {kSubLevel, 45}, {kUnison, 4}, {kDetune, 9},
                          {kCutoff, 1100}, {kReso, 20}, {kAttack, 6000}, {kRelease, 15000},
                          {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 45}, {kTuning, 2}, {kPlanet, 0},
                          {kHarmDrift, 20}, {kStability, 90}, {kRevSize, 95}, {kRevDamp, 45},
                          {kRevMix, 55}, {kBloom, 75}, {kShimmer, 20}, {kEvoSpeed, 15}, {kEvoDepth, 40},
                          {kDrone, 70}, {kSpace, 65}, {kDream, 25}, {kMemory, 10}, {kVoices, 6}});
    prog("COS Event Horizon", {{kMaster, -12.4f}, {kOsc1Wave, 2}, {kOsc1Morph, 70}, {kOsc2Wave, 3}, {kOsc2Morph, 30},
                          {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Fine, -9}, {kOsc2Level, 55},
                          {kSubLevel, 55}, {kUnison, 4}, {kDetune, 16}, {kCutoff, 700}, {kReso, 45},
                          {kLfoRate, 0.03f}, {kLfoDepth, 50}, {kDrive, 35}, {kNoiseLevel, 10},
                          {kNoiseTone, 500}, {kDroneVox, 6}, {kChordLvl, 55}, {kTuning, 2}, {kPlanet, 10},
                          {kHarmDrift, 35}, {kStability, 60}, {kRevSize, 90}, {kRevDamp, 65},
                          {kRevMix, 50}, {kShimmer, 0}, {kDlyMix, 10}, {kEvoSpeed, 25}, {kEvoDepth, 60},
                          {kRandomness, 60}, {kMovement, 55}, {kDrone, 85}, {kSpace, 60}, {kMemory, 35},
                          {kVoices, 6}});
    prog("COS Cosmic Choir", {{kMaster, -12.2f}, {kOsc1Wave, 1}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Morph, 0},
                          {kOsc2Oct, 0}, {kOsc2Semi, 0}, {kOsc2Fine, 7}, {kOsc2Level, 40}, {kUnison, 4},
                          {kDetune, 14}, {kSpread, 90}, {kCutoff, 2600}, {kReso, 30}, {kLfoRate, 0.11f},
                          {kLfoDepth, 30}, {kEnsMix, 60}, {kEnsDepth, 65}, {kAttack, 5000},
                          {kRelease, 12000}, {kDroneVox, 4}, {kVoicing, 2}, {kChordLvl, 60}, {kRoot, 9},
                          {kScale, 2}, {kHarmDrift, 40}, {kStability, 70}, {kTuning, 1}, {kRevSize, 90},
                          {kRevMix, 55}, {kBloom, 80}, {kShimmer, 45}, {kEvoSpeed, 30}, {kEvoDepth, 45},
                          {kMovement, 60}, {kSpace, 60}, {kDream, 45}, {kVoices, 6}});
    prog("DRM Orbit Pad", {{kMaster, -9.9f}, {kOsc1Wave, 2}, {kOsc1Morph, 35}, {kOsc2Wave, 1}, {kOsc2Morph, 50},
                          {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 12},
                          {kCutoff, 2400}, {kReso, 15}, {kAttack, 3500}, {kRelease, 9000},
                          {kDroneVox, 1}, {kChordLvl, 50}, {kOrbit, 1}, {kOrbitLen, 1}, {kEvoSpeed, 45},
                          {kEvoDepth, 55}, {kRandomness, 30}, {kMovement, 60}, {kRevSize, 80},
                          {kRevMix, 50}, {kBloom, 65}, {kShimmer, 25}, {kDlyDiv, 9}, {kDlyMix, 20},
                          {kDream, 60}, {kVoices, 6}});
    prog("DRM Glass Nebula", {{kMaster, -12.5f}, {kOsc1Wave, 0}, {kOsc1Morph, 80}, {kOsc2Wave, 0}, {kOsc2Morph, 30},
                          {kOsc2Oct, 2}, {kOsc2Semi, 0}, {kOsc2Fine, 3}, {kOsc2Level, 30}, {kUnison, 3},
                          {kDetune, 6}, {kSubLevel, 5}, {kCutoff, 7000}, {kReso, 25}, {kAir, 70},
                          {kLowCut, 90}, {kNoiseLevel, 4}, {kNoiseTone, 7000}, {kDroneVox, 10},
                          {kVoicing, 1}, {kChordOct, 1}, {kChordLvl, 45}, {kRoot, 2}, {kScale, 4},
                          {kTuning, 1}, {kHarmDrift, 25}, {kStability, 80}, {kRevSize, 95}, {kRevPre, 90},
                          {kRevDamp, 15}, {kRevMix, 60}, {kBloom, 85}, {kShimmer, 60}, {kEvoSpeed, 35},
                          {kEvoDepth, 35}, {kSpace, 70}, {kDream, 70}, {kVoices, 6}});
    prog("DRM Stardust Pluck", {{kMaster, -8.5f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 8}, {kAttack, 5},
                          {kRelease, 4500}, {kCutoff, 4500}, {kReso, 20}, {kAir, 55}, {kLfoDepth, 10},
                          {kDroneVox, 2}, {kChordOct, 1}, {kChordLvl, 40}, {kScale, 5}, {kDlyDiv, 7},
                          {kDlyFb, 60}, {kDlyTone, 6000}, {kDlyMix, 35}, {kRevSize, 85}, {kRevMix, 50},
                          {kBloom, 40}, {kShimmer, 45}, {kEvoSpeed, 50}, {kEvoDepth, 25}, {kHoldFade, 4000},
                          {kSpace, 60}, {kDream, 50}, {kDrone, 35}});
    prog("MEL Lost Signal", {{kMaster, -10.5f}, {kOsc1Wave, 3}, {kOsc1Morph, 0}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                          {kOsc2Semi, 0}, {kOsc2Fine, -12}, {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 20},
                          {kCutoff, 1400}, {kReso, 40}, {kLfoRate, 0.05f}, {kLfoDepth, 45},
                          {kNoiseLevel, 12}, {kNoiseTone, 1500}, {kDroneVox, 7}, {kVoicing, 1},
                          {kChordLvl, 45}, {kRoot, 9}, {kScale, 1}, {kHarmDrift, 30}, {kStability, 65},
                          {kDlyDiv, 12}, {kDlyFb, 65}, {kDlyTone, 1500}, {kDlyMix, 30}, {kRevSize, 70},
                          {kRevMix, 45}, {kShimmer, 0}, {kEvoSpeed, 35}, {kEvoDepth, 50},
                          {kRandomness, 70}, {kMemory, 70}, {kVoices, 6}});
    prog("MEL Faded Postcard", {{kMaster, -10.3f}, {kOsc1Wave, 2}, {kOsc1Morph, 50}, {kOsc2Wave, 1}, {kOsc2Morph, 20},
                          {kOsc2Oct, 0}, {kOsc2Semi, 0}, {kOsc2Fine, 8}, {kOsc2Level, 50}, {kUnison, 4},
                          {kDetune, 15}, {kSubLevel, 25}, {kCutoff, 1800}, {kReso, 20}, {kEnsMix, 55},
                          {kAttack, 3000}, {kRelease, 10000}, {kDroneVox, 8}, {kChordLvl, 50},
                          {kRoot, 4}, {kScale, 2}, {kTuning, 1}, {kHarmDrift, 20}, {kStability, 75},
                          {kRevSize, 75}, {kRevMix, 50}, {kBloom, 55}, {kShimmer, 10}, {kEvoSpeed, 30},
                          {kEvoDepth, 40}, {kDream, 45}, {kMemory, 60}, {kVoices, 6}});
    prog("MEL Old Observatory", {{kMaster, -9.6f}, {kOsc1Wave, 0}, {kOsc1Morph, 90}, {kOsc2Wave, 2}, {kOsc2Morph, 0},
                          {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Fine, -4}, {kOsc2Level, 35},
                          {kSubLevel, 30}, {kUnison, 3}, {kDetune, 10}, {kCutoff, 1200}, {kReso, 30},
                          {kDrive, 30}, {kNoiseLevel, 8}, {kNoiseTone, 1200}, {kDroneVox, 9},
                          {kVoicing, 2}, {kChordOct, -1}, {kChordLvl, 40}, {kRoot, 2}, {kScale, 3},
                          {kHarmDrift, 35}, {kStability, 80}, {kTuning, 2}, {kPlanet, 8},
                          {kRevSize, 85}, {kRevDamp, 70}, {kRevMix, 55}, {kBloom, 60}, {kShimmer, 0},
                          {kEvoSpeed, 20}, {kEvoDepth, 45}, {kDrone, 65}, {kSpace, 60}, {kDream, 30},
                          {kMemory, 50}, {kVoices, 6}});
    prog("ABY Solar Wind", {{kMaster, -9.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 80}, {kOsc2Wave, 3}, {kOsc2Morph, 50},
                          {kOsc2Oct, 0}, {kOsc2Semi, 6}, {kOsc2Fine, 23}, {kOsc2Level, 50},
                          {kSubLevel, 70}, {kUnison, 4}, {kDetune, 30}, {kNoiseLevel, 45},
                          {kNoiseTone, 700}, {kCutoff, 600}, {kReso, 55}, {kLfoRate, 0.02f},
                          {kLfoDepth, 60}, {kDrive, 50}, {kAir, 0}, {kLowCut, 25}, {kDroneVox, 12},
                          {kChordOct, -1}, {kChordLvl, 35}, {kHarmDrift, 50}, {kStability, 30},
                          {kTuning, 2}, {kPlanet, 6}, {kRevSize, 80}, {kRevDamp, 80}, {kRevMix, 45},
                          {kShimmer, 0}, {kEvoSpeed, 40}, {kEvoDepth, 70}, {kRandomness, 80},
                          {kMovement, 70}, {kDrone, 90}, {kMemory, 40}, {kVoices, 6}});
    prog("ABY Dark Matter", {{kMaster, -7.5f}, {kOsc1Wave, 0}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Morph, 0},
                          {kOsc2Oct, -2}, {kOsc2Semi, 0}, {kOsc2Fine, 5}, {kOsc2Level, 40},
                          {kSubLevel, 80}, {kUnison, 3}, {kDetune, 18}, {kCutoff, 450}, {kReso, 35},
                          {kDrive, 40}, {kNoiseLevel, 15}, {kNoiseTone, 300}, {kAir, 0},
                          {kDroneVox, 1}, {kChordOct, -1}, {kChordLvl, 50}, {kStability, 85},
                          {kDlyMix, 8}, {kRevSize, 70}, {kRevDamp, 85}, {kRevMix, 40}, {kShimmer, 0},
                          {kBloom, 30}, {kEvoSpeed, 20}, {kEvoDepth, 50}, {kDrone, 80}, {kSpace, 40},
                          {kMemory, 55}, {kVoices, 6}});
    prog("ABY Abyssal Tide", {{kMaster, -10.2f}, {kOsc1Wave, 2}, {kOsc1Morph, 0}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                          {kOsc2Semi, 1}, {kOsc2Fine, -30}, {kOsc2Level, 55}, {kSubLevel, 50},
                          {kUnison, 5}, {kDetune, 25}, {kCutoff, 800}, {kReso, 60}, {kLfoRate, 0.06f},
                          {kLfoDepth, 70}, {kNoiseLevel, 25}, {kNoiseTone, 400}, {kDrive, 30},
                          {kDroneVox, 6}, {kChordLvl, 50}, {kScale, 3}, {kHarmDrift, 30},
                          {kStability, 50}, {kDlyDiv, 14}, {kDlyFb, 70}, {kDlyTone, 1000},
                          {kDlyMix, 25}, {kRevSize, 85}, {kRevDamp, 75}, {kRevMix, 50}, {kShimmer, 0},
                          {kEvoSpeed, 45}, {kEvoDepth, 65}, {kRandomness, 70}, {kMovement, 65},
                          {kDrone, 75}, {kSpace, 55}, {kMemory, 30}, {kVoices, 6}});
    prog("FRZ Frozen Moon", {{kMaster, -11.5f}, {kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Morph, 0},
                          {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 5},
                          {kSpread, 100}, {kCutoff, 6000}, {kReso, 10}, {kAir, 75}, {kLowCut, 150},
                          {kNoiseLevel, 6}, {kNoiseTone, 7500}, {kAttack, 8000}, {kRelease, 20000},
                          {kDroneVox, 3}, {kVoicing, 2}, {kChordOct, 1}, {kChordLvl, 40}, {kTuning, 2},
                          {kPlanet, 2}, {kStability, 100}, {kRevSize, 100}, {kRevPre, 150},
                          {kRevDamp, 10}, {kRevMix, 65}, {kBloom, 95}, {kShimmer, 50}, {kEvoSpeed, 8},
                          {kEvoDepth, 20}, {kRandomness, 20}, {kMovement, 40}, {kSpace, 75},
                          {kDream, 35}, {kVoices, 6}});
    prog("FRZ Ice Cathedral", {{kMaster, -12.7f}, {kOsc1Wave, 1}, {kOsc1Morph, 70}, {kOsc2Wave, 0}, {kOsc2Morph, 40},
                          {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Fine, 2}, {kOsc2Level, 40}, {kUnison, 3},
                          {kDetune, 7}, {kSpread, 95}, {kCutoff, 4500}, {kAir, 60}, {kLowCut, 110},
                          {kAttack, 7000}, {kRelease, 18000}, {kDroneVox, 11}, {kVoicing, 1},
                          {kChordLvl, 55}, {kScale, 4}, {kTuning, 1}, {kHarmDrift, 15},
                          {kStability, 95}, {kRevSize, 100}, {kRevPre, 60}, {kRevDamp, 20},
                          {kRevMix, 65}, {kBloom, 90}, {kShimmer, 65}, {kEvoSpeed, 12}, {kEvoDepth, 25},
                          {kSpace, 70}, {kDream, 40}, {kVoices, 6}});
    prog("FRZ Still Aurora", {{kMaster, -12.3f}, {kOsc1Wave, 0}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Morph, 0},
                          {kOsc2Oct, 0}, {kOsc2Semi, 7}, {kOsc2Fine, 3}, {kOsc2Level, 45}, {kUnison, 3},
                          {kDetune, 6}, {kSpread, 85}, {kCutoff, 3000}, {kReso, 15}, {kAir, 50},
                          {kWow, 3}, {kDrift, 15}, {kAttack, 9000}, {kRelease, 20000}, {kDroneVox, 4},
                          {kChordOct, 1}, {kChordLvl, 45}, {kRoot, 7}, {kScale, 4}, {kTuning, 1},
                          {kStability, 100}, {kRevSize, 95}, {kRevDamp, 30}, {kRevMix, 60},
                          {kBloom, 85}, {kShimmer, 35}, {kEvoSpeed, 5}, {kEvoDepth, 30},
                          {kRandomness, 15}, {kMovement, 30}, {kSpace, 65}, {kDream, 20}, {kVoices, 6}});
    // Phase 5 programs (MOV = movement). Sources: 1-4 LFO 1-4, 5-7 Grav 1-3. Dest: 1 Pitch
    // 2 Detune 3 Cutoff 4 Reso 5 Layer 6 Pan 7 Width 8 Rev Send 9 Dly Fdbk 10 Shimmer.
    // LFO shapes: 0 Sine 1 Triangle 2 Saw 3 Square 4 S&H 5 Smooth.
    prog("MOV Gravity Well", {{kMaster, -9.9f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Semi, 0}, {kOsc2Level, 45}, {kSubLevel, 35}, {kUnison, 4}, {kDetune, 10},
                          {kCutoff, 1300}, {kReso, 25}, {kAttack, 5000}, {kRelease, 14000},
                          {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 45}, {kStability, 90},
                          {kRevSize, 90}, {kRevMix, 55}, {kBloom, 75}, {kShimmer, 20}, {kEvoSpeed, 20},
                          {kEvoDepth, 25}, {kGravity, 75}, {kGravRate, 25}, {kLfo3Rate, 0.02f},
                          {kM1Src, 3}, {kM1Dst, 3}, {kM1Amt, 30}, {kM2Src, 6}, {kM2Dst, 4}, {kM2Amt, 30},
                          {kDrone, 65}, {kVoices, 6}});
    prog("MOV Comet Trail", {{kMaster, -12.6f}, {kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 1}, {kOsc2Morph, 20},
                          {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 8},
                          {kSpread, 90}, {kCutoff, 3500}, {kAir, 60}, {kAttack, 4000}, {kRelease, 15000},
                          {kDroneVox, 1}, {kChordLvl, 50}, {kDlyMix, 22}, {kDlyFb, 50}, {kRevSize, 95},
                          {kRevMix, 55}, {kBloom, 85}, {kShimmer, 45}, {kFlySpeed, 35}, {kFlyDist, 25},
                          {kFlyDir, 2}, {kLfo1Rate, 0.05f}, {kM1Src, 1}, {kM1Dst, 7}, {kM1Amt, 45},
                          {kLfo2Shape, 5}, {kLfo2Rate, 0.02f}, {kM2Src, 2}, {kM2Dst, 10}, {kM2Amt, 40},
                          {kSpace, 65}, {kDream, 30}, {kVoices, 6}});
    prog("MOV Tidal Pulse", {{kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Morph, 10},
                          {kOsc2Semi, 0}, {kOsc2Fine, -5}, {kOsc2Level, 50}, {kUnison, 4}, {kDetune, 12},
                          {kCutoff, 1600}, {kReso, 35}, {kAttack, 3000}, {kRelease, 12000},
                          {kDroneVox, 8}, {kVoicing, 1}, {kChordLvl, 40}, {kScale, 2}, {kStability, 85},
                          {kDlyMix, 25}, {kDlyFb, 45}, {kRevMix, 50}, {kGravity, 40}, {kGravRate, 60},
                          {kLfo4Rate, 0.2f}, {kM1Src, 4}, {kM1Dst, 3}, {kM1Amt, 30},
                          {kLfo3Shape, 4}, {kLfo3Rate, 0.06f}, {kM2Src, 3}, {kM2Dst, 5}, {kM2Amt, 45},
                          {kLfo2Shape, 5}, {kM3Src, 2}, {kM3Dst, 1}, {kM3Amt, 4},
                          {kM4Src, 1}, {kM4Dst, 9}, {kM4Amt, 25}, {kMemory, 35}, {kVoices, 6}});
    // Phase 6 programs (STR = Constellation). Star Div: 13 = 1/2, 15 = 1/1, 16 = 2/1.
    prog("STR Constellation", {{kMaster, -11.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 8}, {kSpread, 85},
                          {kCutoff, 2600}, {kAir, 55}, {kAttack, 5000}, {kRelease, 14000},
                          {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 40}, {kRoot, 2}, {kScale, 4},
                          {kTuning, 1}, {kStability, 95}, {kDlyDiv, 13}, {kDlyFb, 45}, {kDlyMix, 18},
                          {kRevSize, 95}, {kRevMix, 58}, {kBloom, 85}, {kShimmer, 45}, {kEvoSpeed, 20},
                          {kEvoDepth, 25}, {kSpace, 65}, {kDream, 45}, {kVoices, 6},
                          {kStarOn, 1}, {kStarLvl, 55}, {kStarDens, 40}, {kStarLen, 4.5f},
                          {kStarSync, 1}, {kStarDiv, 13}, {kStarRange, 2}, {kStarOct, 1},
                          {kStarTone, 55}, {kStarWidth, 75}});
    prog("STR Distant Lights", {{kMaster, -10.5f}, {kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Semi, 0}, {kOsc2Fine, -6}, {kOsc2Level, 40}, {kSubLevel, 35}, {kUnison, 3},
                          {kDetune, 14}, {kCutoff, 1100}, {kReso, 25}, {kDrive, 25}, {kAttack, 4000},
                          {kRelease, 12000}, {kDroneVox, 7}, {kChordOct, -1}, {kChordLvl, 45},
                          {kRoot, 9}, {kScale, 1}, {kHarmDrift, 20}, {kStability, 80}, {kRevSize, 85},
                          {kRevDamp, 65}, {kRevMix, 55}, {kBloom, 60}, {kShimmer, 0}, {kEvoSpeed, 25},
                          {kEvoDepth, 40}, {kDrone, 65}, {kMemory, 60}, {kVoices, 6},
                          {kStarOn, 1}, {kStarLvl, 50}, {kStarDens, 45}, {kStarLen, 7.0f},
                          {kStarSync, 0}, {kStarRate, 3.5f}, {kStarMode, 1}, {kStarRange, 2},
                          {kStarOct, 0}, {kStarTone, 15}, {kStarWidth, 50}});
    prog("STR Night Bells", {{kMaster, -10.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, 0},
                          {kOsc2Semi, 0}, {kOsc2Fine, 4}, {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 6},
                          {kSpread, 90}, {kCutoff, 1800}, {kAttack, 7000}, {kRelease, 18000},
                          {kDroneVox, 1}, {kChordLvl, 45}, {kRoot, 7}, {kScale, 5}, {kTuning, 2},
                          {kPlanet, 2}, {kStability, 100}, {kDlyDiv, 15}, {kDlyFb, 55}, {kDlyTone, 2500},
                          {kDlyMix, 22}, {kRevSize, 100}, {kRevDamp, 35}, {kRevMix, 62}, {kBloom, 90},
                          {kShimmer, 30}, {kEvoSpeed, 10}, {kEvoDepth, 20}, {kSpace, 70}, {kDream, 30},
                          {kMemory, 25}, {kVoices, 6}, {kGravity, 35},
                          {kStarOn, 1}, {kStarLvl, 60}, {kStarDens, 30}, {kStarLen, 9.0f},
                          {kStarSync, 1}, {kStarDiv, 15}, {kStarRange, 3}, {kStarOct, 0},
                          {kStarTone, 75}, {kStarWidth, 90}});
    // 1.10 Colour programs (appended; COL = formant filter / tuned resonator).
    prog("COL Cosmic Choir", {{kMaster, -11.9f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                          {kOsc2Semi, 0}, {kOsc2Fine, 7}, {kOsc2Level, 60}, {kUnison, 5}, {kDetune, 16},
                          {kSpread, 85}, {kCutoff, 5000}, {kReso, 10}, {kAttack, 5000}, {kRelease, 12000},
                          {kNoiseLevel, 10}, {kNoiseTone, 3000}, {kDroneVox, 3}, {kVoicing, 1},
                          {kChordLvl, 45}, {kTuning, 1}, {kStability, 85}, {kRevMode, 1}, {kRevSize, 90},
                          {kRevMix, 55}, {kBloom, 75}, {kShimmer, 25}, {kEvoSpeed, 25}, {kEvoDepth, 25},
                          {kDream, 35}, {kVoices, 6},
                          {kVowel, 0}, {kVowelMove, 70}, {kFmtShift, 0}, {kFmtMix, 85},
                          {kResoMix, 20}, {kResoDecay, 2.5f}, {kResoBright, 40}});
    prog("COL Glass Resonance", {{kMaster, -12.3f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 0}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 6}, {kSpread, 80},
                          {kCutoff, 3500}, {kAttack, 3000}, {kRelease, 15000}, {kNoiseLevel, 18},
                          {kNoiseTone, 5000}, {kDroneVox, 1}, {kChordLvl, 40}, {kTuning, 1},
                          {kStability, 95}, {kRevSize, 85}, {kRevDamp, 30}, {kRevMix, 50}, {kBloom, 70},
                          {kShimmer, 20}, {kEvoSpeed, 15}, {kEvoDepth, 20}, {kSpace, 65}, {kVoices, 6},
                          {kResoMix, 70}, {kResoDecay, 8.0f}, {kResoBright, 85}});
    prog("COL Vowel Dusk", {{kMaster, -9.8f}, {kOsc1Wave, 2}, {kOsc1Morph, 50}, {kOsc2Wave, 3}, {kOsc2Morph, 30},
                          {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Fine, -5}, {kOsc2Level, 50}, {kUnison, 4},
                          {kDetune, 14}, {kSubLevel, 30}, {kCutoff, 2600}, {kReso, 20}, {kAttack, 4500},
                          {kRelease, 14000}, {kDroneVox, 7}, {kChordLvl, 40}, {kRoot, 2}, {kScale, 1},
                          {kDrive, 35}, {kEnsMix, 50}, {kRevSize, 75}, {kRevDamp, 65}, {kRevMix, 50},
                          {kShimmer, 0}, {kEvoSpeed, 20}, {kEvoDepth, 35}, {kMemory, 45}, {kVoices, 6},
                          {kVowel, 80}, {kVowelMove, 40}, {kFmtShift, -3}, {kFmtMix, 70},
                          {kResoMix, 35}, {kResoDecay, 4.0f}, {kResoBright, 25}});
    // 1.11 sound bank (appended, 28-39): the families again with Lush / Colour, plus EXP
    // (Express: made to be played with pad pressure and the mod wheel). Rev Mode 1 = Lush,
    // Shim Intvl 0 +12, 1 +7, 2 +19, 3 -12. Express dests: 1 Pitch 2 Detune 3 Cutoff 4 Reso
    // 5 Layer 6 Pan 7 Width 8 Rev Send 9 Dly Fdbk 10 Shimmer. Master trims match Init's level.
    prog("COS Lush Horizon", {{kMaster, -12.4f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Morph, 20},
                          {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Level, 45}, {kSubLevel, 30}, {kUnison, 4},
                          {kDetune, 10}, {kSpread, 85}, {kCutoff, 1800}, {kReso, 15}, {kAttack, 6000},
                          {kRelease, 16000}, {kDroneVox, 3}, {kVoicing, 2}, {kChordLvl, 40},
                          {kTuning, 2}, {kPlanet, 7}, {kStability, 95}, {kRevMode, 1}, {kShimInt, 1},
                          {kRevSize, 95}, {kRevMix, 58}, {kBloom, 85}, {kShimmer, 35}, {kEvoSpeed, 10},
                          {kEvoDepth, 30}, {kSpace, 65}, {kDream, 35}, {kVoices, 6}});
    prog("DRM Velvet Sky", {{kMaster, -10.0f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Morph, 40},
                          {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Fine, 5}, {kOsc2Level, 40}, {kUnison, 5},
                          {kDetune, 9}, {kSpread, 90}, {kCutoff, 3200}, {kAir, 55}, {kAttack, 4000},
                          {kRelease, 12000}, {kDroneVox, 4}, {kChordLvl, 40}, {kRoot, 5}, {kScale, 4},
                          {kStability, 90}, {kEnsMix, 45}, {kDlyMix, 15}, {kRevMode, 1}, {kRevSize, 85},
                          {kRevMix, 52}, {kBloom, 75}, {kShimmer, 30}, {kEvoSpeed, 30}, {kEvoDepth, 30},
                          {kDream, 55}, {kVoices, 6}});
    prog("MEL Rainy Window", {{kMaster, -4.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 60}, {kOsc2Wave, 1}, {kOsc2Morph, 30},
                          {kOsc2Semi, 0}, {kOsc2Fine, -7}, {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 15},
                          {kCutoff, 1400}, {kReso, 20}, {kDrive, 30}, {kAttack, 3500}, {kRelease, 11000},
                          {kNoiseLevel, 12}, {kNoiseTone, 1800}, {kDroneVox, 7}, {kChordLvl, 40},
                          {kRoot, 9}, {kScale, 1}, {kHarmDrift, 15}, {kStability, 80}, {kEnsMix, 45},
                          {kRevSize, 75}, {kRevDamp, 70}, {kRevMix, 48}, {kShimmer, 0}, {kEvoSpeed, 25},
                          {kEvoDepth, 35}, {kMemory, 70}, {kVoices, 6},
                          {kVowel, 60}, {kVowelMove, 25}, {kFmtMix, 35}});
    prog("ABY Sunken Choir", {{kMaster, -13.8f}, {kOsc1Wave, 2}, {kOsc1Morph, 10}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Semi, 0}, {kOsc2Fine, 6}, {kOsc2Level, 55}, {kSubLevel, 40}, {kUnison, 4},
                          {kDetune, 14}, {kCutoff, 1500}, {kReso, 20}, {kAttack, 7000}, {kRelease, 18000},
                          {kDroneVox, 6}, {kChordLvl, 45}, {kScale, 3}, {kTuning, 1}, {kStability, 90},
                          {kRevMode, 1}, {kShimInt, 3}, {kRevSize, 95}, {kRevDamp, 60}, {kRevMix, 58},
                          {kBloom, 80}, {kShimmer, 30}, {kEvoSpeed, 10}, {kEvoDepth, 30}, {kDrone, 70},
                          {kMemory, 30}, {kVoices, 6},
                          {kVowel, 85}, {kVowelMove, 40}, {kFmtShift, -5}, {kFmtMix, 75}});
    prog("FRZ Glacier Hymn", {{kMaster, -13.4f}, {kOsc1Wave, 0}, {kOsc1Morph, 70}, {kOsc2Wave, 0}, {kOsc2Morph, 20},
                          {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 6},
                          {kSpread, 90}, {kCutoff, 4000}, {kAir, 60}, {kWow, 4}, {kDrift, 15},
                          {kAttack, 9000}, {kRelease, 22000}, {kDroneVox, 5}, {kChordOct, 1},
                          {kChordLvl, 40}, {kRoot, 4}, {kScale, 4}, {kTuning, 1}, {kStability, 100},
                          {kRevMode, 1}, {kShimInt, 2}, {kRevSize, 100}, {kRevDamp, 25}, {kRevMix, 62},
                          {kBloom, 90}, {kShimmer, 40}, {kEvoSpeed, 5}, {kEvoDepth, 25}, {kRandomness, 20},
                          {kSpace, 70}, {kDream, 30}, {kVoices, 6}});
    prog("MOV Drifting Moons", {{kMaster, -10.3f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 2}, {kOsc2Morph, 20},
                          {kOsc2Semi, 7}, {kOsc2Level, 45}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80},
                          {kCutoff, 2000}, {kReso, 25}, {kAttack, 5000}, {kRelease, 14000},
                          {kDroneVox, 1}, {kChordLvl, 45}, {kRoot, 2}, {kScale, 2}, {kStability, 90},
                          {kDlyMix, 20}, {kDlyFb, 45}, {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 55},
                          {kBloom, 80}, {kShimmer, 25}, {kGravity, 60}, {kGravRate, 45},
                          {kLfo1Shape, 5}, {kLfo1Rate, 0.03f}, {kM1Src, 1}, {kM1Dst, 5}, {kM1Amt, 50},
                          {kLfo2Rate, 0.011f}, {kM2Src, 2}, {kM2Dst, 3}, {kM2Amt, 30},
                          {kM3Src, 7}, {kM3Dst, 10}, {kM3Amt, 35}, {kSpace, 60}, {kDream, 25}, {kVoices, 6}});
    prog("STR Lush Starfield", {{kMaster, -12.2f}, {kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Semi, 0}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 7}, {kSpread, 85},
                          {kCutoff, 2400}, {kAir, 50}, {kAttack, 6000}, {kRelease, 16000},
                          {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 40}, {kRoot, 4}, {kScale, 5},
                          {kTuning, 1}, {kStability, 100}, {kDlyDiv, 13}, {kDlyFb, 50}, {kDlyMix, 18},
                          {kRevMode, 1}, {kShimInt, 1}, {kRevSize, 95}, {kRevMix, 58}, {kBloom, 85},
                          {kShimmer, 35}, {kEvoSpeed, 15}, {kEvoDepth, 20}, {kSpace, 65}, {kDream, 35},
                          {kVoices, 6}, {kStarOn, 1}, {kStarLvl, 55}, {kStarDens, 35}, {kStarLen, 6.0f},
                          {kStarSync, 1}, {kStarDiv, 13}, {kStarRange, 3}, {kStarOct, 0},
                          {kStarTone, 60}, {kStarWidth, 85}});
    prog("COL Singing Bowls", {{kMaster, -13.3f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 7}, {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 5}, {kSpread, 70},
                          {kCutoff, 2500}, {kAttack, 2500}, {kRelease, 14000}, {kNoiseLevel, 14},
                          {kNoiseTone, 3500}, {kDroneVox, 2}, {kChordLvl, 40}, {kRoot, 7}, {kScale, 5},
                          {kTuning, 2}, {kPlanet, 3}, {kStability, 100}, {kRevSize, 90}, {kRevDamp, 35},
                          {kRevMix, 55}, {kBloom, 75}, {kShimmer, 15}, {kEvoSpeed, 10}, {kEvoDepth, 20},
                          {kSpace, 60}, {kVoices, 6},
                          {kResoMix, 60}, {kResoDecay, 10.0f}, {kResoBright, 60}});
    // EXP: press harder = opens and blooms, wheel = shimmer / formant sweep feel.
    prog("EXP Breath Pad", {{kMaster, -8.2f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Morph, 40},
                          {kOsc2Semi, 0}, {kOsc2Fine, 6}, {kOsc2Level, 50}, {kUnison, 4}, {kDetune, 11},
                          {kCutoff, 700}, {kReso, 25}, {kAttack, 1500}, {kRelease, 9000},
                          {kNoiseLevel, 12}, {kNoiseTone, 2500}, {kDroneVox, 1}, {kChordLvl, 40},
                          {kRevSize, 80}, {kRevMix, 48}, {kBloom, 70}, {kShimmer, 10}, {kEvoDepth, 20},
                          {kVoices, 6}, {kPrsDst1, 3}, {kPrsAmt1, 80}, {kPrsDst2, 8}, {kPrsAmt2, 50},
                          {kWhlDst1, 10}, {kWhlAmt1, 70}, {kWhlDst2, 2}, {kWhlAmt2, 40},
                          {kPrsGlide, 450}, {kPrsCurve, 0}});
    prog("EXP Swell Choir", {{kMaster, -11.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                          {kOsc2Semi, 0}, {kOsc2Fine, -8}, {kOsc2Level, 55}, {kUnison, 4}, {kDetune, 14},
                          {kCutoff, 3000}, {kAttack, 2500}, {kRelease, 10000}, {kDroneVox, 3},
                          {kChordLvl, 40}, {kRoot, 2}, {kScale, 1}, {kTuning, 1}, {kStability, 90},
                          {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 52}, {kBloom, 80}, {kShimmer, 20},
                          {kEvoDepth, 25}, {kVoices, 6}, {kPrsDst1, 5}, {kPrsAmt1, 70}, {kPrsDst2, 8},
                          {kPrsAmt2, 60}, {kWhlDst1, 10}, {kWhlAmt1, 80}, {kWhlDst2, 7}, {kWhlAmt2, 50},
                          {kPrsGlide, 300},
                          {kVowel, 20}, {kVowelMove, 30}, {kFmtMix, 70}});
    prog("EXP Wind Organ", {{kMaster, -10.3f}, {kOsc1Wave, 3}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 0}, {kOsc2Level, 40}, {kSubLevel, 30}, {kUnison, 3}, {kDetune, 6},
                          {kCutoff, 1200}, {kReso, 30}, {kAttack, 800}, {kRelease, 7000},
                          {kNoiseLevel, 20}, {kNoiseTone, 1500}, {kDroneVox, 2}, {kChordLvl, 45},
                          {kStability, 95}, {kEnsMix, 50}, {kDlyMix, 12}, {kRevSize, 75}, {kRevMix, 45},
                          {kBloom, 60}, {kShimmer, 5}, {kEvoDepth, 20}, {kMemory, 25}, {kVoices, 6},
                          {kPrsDst1, 3}, {kPrsAmt1, 70}, {kPrsDst2, 2}, {kPrsAmt2, 40},
                          {kWhlDst1, 9}, {kWhlAmt1, 50}, {kWhlDst2, 8}, {kWhlAmt2, 60},
                          {kPrsGlide, 200}, {kPrsCurve, 2}});
    prog("EXP Pressure Glow", {{kMaster, -11.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 60}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 5}, {kDetune, 8}, {kSpread, 90},
                          {kCutoff, 1600}, {kAir, 50}, {kAttack, 3000}, {kRelease, 14000},
                          {kDroneVox, 4}, {kChordLvl, 40}, {kRoot, 7}, {kScale, 4}, {kStability, 95},
                          {kRevMode, 1}, {kShimInt, 2}, {kRevSize, 95}, {kRevMix, 55}, {kBloom, 85},
                          {kShimmer, 15}, {kEvoSpeed, 20}, {kEvoDepth, 25}, {kDream, 40}, {kVoices, 6},
                          {kPrsDst1, 10}, {kPrsAmt1, 80}, {kPrsDst2, 3}, {kPrsAmt2, 50},
                          {kWhlDst1, 7}, {kWhlAmt1, 60}, {kWhlDst2, 8}, {kWhlAmt2, 50},
                          {kPrsGlide, 800},
                          {kResoMix, 25}, {kResoDecay, 4.0f}, {kResoBright, 70}});
    // 1.15 Grain programs (appended, 40-43; GRN = granular cloud from the drone itself).
    // Master trims level-match them to Init (graintest prints the table).
    prog("GRN Stardust Cloud", {{kMaster, -6.7f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Morph, 30},
                          {kOsc2Oct, 1}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 9}, {kSpread, 80},
                          {kCutoff, 2600}, {kAir, 40}, {kAttack, 3000}, {kRelease, 12000},
                          {kDroneVox, 1}, {kChordLvl, 40}, {kStability, 95}, {kRevSize, 85},
                          {kRevMix, 50}, {kBloom, 70}, {kShimmer, 15}, {kEvoDepth, 25}, {kDream, 30}, {kVoices, 6},
                          {kGrainMix, 45}, {kGrainSize, 160}, {kGrainDens, 14}, {kGrainPitch, 0},
                          {kGrainSpray, 45}, {kGrainSprd, 85}, {kGrainRev, 20}});
    prog("GRN Octave Halo", {{kMaster, -11.0f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Morph, 20},
                          {kOsc2Level, 45}, {kUnison, 4}, {kDetune, 10}, {kSpread, 75}, {kCutoff, 1800},
                          {kAttack, 4000}, {kRelease, 14000}, {kDroneVox, 2}, {kChordLvl, 40}, {kRoot, 9},
                          {kScale, 1}, {kStability, 100}, {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 55},
                          {kBloom, 80}, {kShimmer, 10}, {kEvoSpeed, 15}, {kEvoDepth, 20}, {kVoices, 6},
                          {kGrainMix, 40}, {kGrainSize, 260}, {kGrainDens, 10}, {kGrainPitch, 1},
                          {kGrainSpray, 30}, {kGrainSprd, 90}, {kGrainRev, 0}});
    prog("GRN Reverse Tides", {{kMaster, -10.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Fine, -7}, {kOsc2Level, 50}, {kSubLevel, 20}, {kUnison, 3}, {kDetune, 12},
                          {kCutoff, 1200}, {kReso, 20}, {kAttack, 5000}, {kRelease, 16000}, {kDroneVox, 1},
                          {kChordLvl, 45}, {kStability, 90}, {kDrive, 20}, {kRevSize, 90}, {kRevDamp, 55},
                          {kRevMix, 55}, {kBloom, 75}, {kEvoDepth, 30}, {kMemory, 35}, {kVoices, 6},
                          {kGrainMix, 55}, {kGrainSize, 420}, {kGrainDens, 6}, {kGrainPitch, 3},
                          {kGrainSpray, 60}, {kGrainSprd, 70}, {kGrainRev, 70}});
    prog("GRN Glitter Rain", {{kMaster, -11.0f}, {kOsc1Wave, 0}, {kOsc1Morph, 70}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Semi, 7}, {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 6}, {kSpread, 85},
                          {kCutoff, 3200}, {kAir, 50}, {kAttack, 2000}, {kRelease, 12000}, {kDroneVox, 3},
                          {kChordLvl, 35}, {kRoot, 4}, {kScale, 5}, {kTuning, 1}, {kStability, 100},
                          {kDlyDiv, 13}, {kDlyFb, 45}, {kDlyMix, 15}, {kRevMode, 1}, {kShimInt, 1},
                          {kRevSize, 95}, {kRevMix, 58}, {kBloom, 85}, {kShimmer, 20}, {kEvoDepth, 20},
                          {kDream, 40}, {kVoices, 6},
                          {kGrainMix, 50}, {kGrainSize, 45}, {kGrainDens, 28}, {kGrainPitch, 4},
                          {kGrainSpray, 85}, {kGrainSprd, 100}, {kGrainRev, 30}});
    // 1.18 Sympathetic-strings programs (appended, 44-46; SYM = strings tuned to the scale that
    // the drone makes ring). Master trims level-match them to Init (stringtest prints the table).
    prog("SYM Taraf Dawn", {{kMaster, -9.3f}, {kOsc1Wave, 2}, {kOsc1Morph, 45}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kSubLevel, 15}, {kUnison, 3}, {kDetune, 8}, {kSpread, 60},
                          {kCutoff, 1500}, {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 45},
                          {kRoot, 2}, {kScale, 3}, {kTuning, 1}, {kStability, 95}, {kRevSize, 80},
                          {kRevMix, 40}, {kBloom, 60}, {kShimmer, 5}, {kEvoDepth, 20}, {kMemory, 20}, {kVoices, 6},
                          {kStrMix, 60}, {kStrDecay, 12.0f}, {kStrBright, 70}, {kStrSpread, 80}, {kStrRange, 1},
                          {kStrDetune, 20}});
    prog("SYM Glass Harp", {{kMaster, -11.2f}, {kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 5}, {kSpread, 80}, {kCutoff, 3000},
                          {kAir, 50}, {kAttack, 2500}, {kRelease, 14000}, {kDroneVox, 3}, {kChordLvl, 40},
                          {kRoot, 7}, {kScale, 4}, {kTuning, 1}, {kStability, 100}, {kRevMode, 1}, {kShimInt, 0},
                          {kRevSize, 90}, {kRevMix, 50}, {kBloom, 80}, {kShimmer, 15}, {kEvoDepth, 15},
                          {kDream, 40}, {kVoices, 6},
                          {kStrMix, 55}, {kStrDecay, 18.0f}, {kStrBright, 90}, {kStrSpread, 100}, {kStrRange, 2},
                          {kStrDetune, 5}});
    prog("SYM Dusk Strings", {{kMaster, -8.5f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Fine, -6}, {kOsc2Level, 45}, {kSubLevel, 25}, {kUnison, 4}, {kDetune, 10},
                          {kCutoff, 900}, {kReso, 20}, {kAttack, 4000}, {kRelease, 16000}, {kDroneVox, 1},
                          {kChordLvl, 40}, {kRoot, 9}, {kScale, 5}, {kStability, 90}, {kDrive, 15},
                          {kRevSize, 90}, {kRevDamp, 60}, {kRevMix, 50}, {kBloom, 70}, {kEvoDepth, 25},
                          {kMemory, 40}, {kVoices, 6},
                          {kStrMix, 65}, {kStrDecay, 25.0f}, {kStrBright, 25}, {kStrSpread, 60}, {kStrRange, 0},
                          {kStrDetune, 35}});
    // 1.19 programs (appended, 47-49): the mod matrix / Express move the Grain and Strings stages
    // (1.19 destinations). Master trims level-match them to Init (modnewtest prints the table).
    prog("MOV Breathing Cloud", {{kMaster, -9.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Morph, 30},
                          {kOsc2Oct, 1}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 9}, {kSpread, 80},
                          {kCutoff, 2400}, {kAir, 40}, {kAttack, 3000}, {kRelease, 12000},
                          {kDroneVox, 1}, {kChordLvl, 40}, {kStability, 95}, {kRevSize, 85},
                          {kRevMix, 50}, {kBloom, 70}, {kShimmer, 15}, {kEvoDepth, 20}, {kVoices, 6},
                          {kLfo1Shape, 0}, {kLfo1Rate, 0.07f}, {kLfo2Shape, 1}, {kLfo2Rate, 0.04f},
                          {kLfo3Shape, 5}, {kLfo3Rate, 0.02f},
                          {kM1Src, 2}, {kM1Dst, Move::kGrainMix}, {kM1Amt, 50},
                          {kM2Src, 3}, {kM2Dst, Move::kGrainSize}, {kM2Amt, 45},
                          {kM3Src, 1}, {kM3Dst, Move::kGrainSpray}, {kM3Amt, 35},
                          {kGrainMix, 30}, {kGrainSize, 150}, {kGrainDens, 14}, {kGrainPitch, 0},
                          {kGrainSpray, 40}, {kGrainSprd, 90}, {kGrainRev, 20}});
    prog("MOV Tidal Strings", {{kMaster, -11.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kSubLevel, 15}, {kUnison, 3}, {kDetune, 8}, {kSpread, 65},
                          {kCutoff, 1600}, {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 45},
                          {kRoot, 2}, {kScale, 1}, {kTuning, 1}, {kStability, 95}, {kRevSize, 85},
                          {kRevMix, 45}, {kBloom, 65}, {kShimmer, 10}, {kEvoDepth, 20}, {kVoices, 6},
                          {kLfo1Shape, 0}, {kLfo1Rate, 0.05f}, {kLfo2Shape, 1}, {kLfo2Rate, 0.035f},
                          {kLfo3Shape, 5}, {kLfo3Rate, 0.015f},
                          {kM1Src, 2}, {kM1Dst, Move::kStrMix}, {kM1Amt, 45},
                          {kM2Src, 3}, {kM2Dst, Move::kStrBright}, {kM2Amt, 40},
                          {kM3Src, 1}, {kM3Dst, Move::kStrDecay}, {kM3Amt, 25},
                          {kStrMix, 45}, {kStrDecay, 12.0f}, {kStrBright, 55}, {kStrSpread, 85}, {kStrRange, 1},
                          {kStrDetune, 20}});
    prog("EXP Cloud Breath", {{kMaster, -10.1f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 8}, {kSpread, 75}, {kCutoff, 2200},
                          {kAir, 40}, {kAttack, 2500}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 40},
                          {kRoot, 7}, {kScale, 4}, {kTuning, 1}, {kStability, 95},
                          {kRevSize, 90}, {kRevMix, 50}, {kBloom, 75}, {kShimmer, 15}, {kEvoDepth, 20}, {kVoices, 6},
                          {kPrsDst1, Move::kGrainMix}, {kPrsAmt1, 70}, {kPrsDst2, Move::kGrainDens}, {kPrsAmt2, 40},
                          {kWhlDst1, Move::kStrMix}, {kWhlAmt1, 70}, {kWhlDst2, Move::kStrBright}, {kWhlAmt2, 40},
                          {kPrsGlide, 600},
                          {kGrainMix, 15}, {kGrainSize, 180}, {kGrainDens, 10}, {kGrainPitch, 1},
                          {kGrainSpray, 45}, {kGrainSprd, 90}, {kGrainRev, 15},
                          {kStrMix, 15}, {kStrDecay, 14.0f}, {kStrBright, 60}, {kStrSpread, 90}, {kStrRange, 2},
                          {kStrDetune, 15}});
    // 1.20 Texture programs (appended, 50-52; TEX = a factory texture from Content/Textures played
    // by every voice). The texture is chosen by file name (slot 1 if the file was removed). Master
    // trims level-match them to Init (texturetest prints the table).
    prog("TEX Choir Veil", {{kMaster, -7.3f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70}, {kCutoff, 3200},
                          {kAir, 40}, {kAttack, 3500}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 30},
                          {kStability, 95}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 70}, {kShimmer, 10},
                          {kEvoDepth, 15}, {kDream, 40}, {kVoices, 6},
                          {kTexMix, 70}, {kTexSlot, (float)texSlotOf("01 Choir.wav")}, {kTexPitch, 1}, {kTexScan, 25},
                          {kTexPos, 10}, {kTexGrain, 450}, {kTexTone, 45}, {kTexWidth, 75}});
    prog("TEX Organ Memory", {{kMaster, -4.2f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 35}, {kSubLevel, 20}, {kUnison, 3}, {kDetune, 10}, {kSpread, 60},
                          {kCutoff, 1400}, {kReso, 15}, {kAttack, 3000}, {kRelease, 10000}, {kDroneVox, 1},
                          {kChordLvl, 35}, {kStability, 90}, {kDrive, 20}, {kRevSize, 80}, {kRevDamp, 55},
                          {kRevMix, 40}, {kBloom, 55}, {kEvoDepth, 20}, {kMemory, 50}, {kVoices, 6},
                          {kTexMix, 65}, {kTexSlot, (float)texSlotOf("04 Organ.wav")}, {kTexPitch, 0}, {kTexScan, 15},
                          {kTexPos, 30}, {kTexGrain, 700}, {kTexTone, 35}, {kTexWidth, 60}});
    prog("TEX Bell Garden", {{kMaster, -9.0f}, {kOsc1Wave, 0}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 6}, {kSpread, 80}, {kCutoff, 5000},
                          {kAir, 50}, {kAttack, 2500}, {kRelease, 14000}, {kDroneVox, 3}, {kChordLvl, 30},
                          {kRoot, 0}, {kScale, 4}, {kStability, 100}, {kRevMode, 1}, {kShimInt, 0},
                          {kRevSize, 90}, {kRevMix, 50}, {kBloom, 80}, {kShimmer, 15}, {kEvoDepth, 15},
                          {kDream, 50}, {kVoices, 6},
                          {kTexMix, 60}, {kTexSlot, (float)texSlotOf("05 Bells.wav")}, {kTexPitch, 1}, {kTexScan, 40},
                          {kTexPos, 0}, {kTexGrain, 900}, {kTexTone, 55}, {kTexWidth, 90}});

    // 1.22 Water programs (appended, 53-58; WTR = a Water scene on a soft drone). The drop is
    // the Real replica unless the program says Synth. Master trims are first estimates (by ear,
    // to be level-matched like the TEX programs).
    prog("WTR Raindrops", {{kMaster, -9.1f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70}, {kCutoff, 1800},
                          {kAttack, 3000}, {kRelease, 10000}, {kDroneVox, 1}, {kChordLvl, 30}, {kStability, 95},
                          {kRevSize, 80}, {kRevMix, 40}, {kBloom, 60}, {kShimmer, 8}, {kEvoDepth, 15}, {kDream, 30},
                          {kVoices, 6},
                          {kWaterOn, 1}, {kWaterLvl, 75}, {kWaterScene, 0}, {kDropSrc, 1}, {kDropDens, 45},
                          {kDropNotes, 1}, {kSceneAmt, 45}, {kWaterBed, 1}, {kBedLvl, 40}, {kWaterWidth, 75}});
    prog("WTR Shoreline", {{kMaster, -8.3f}, {kOsc1Wave, 1}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 2200},
                          {kAttack, 4000}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 30}, {kStability, 90},
                          {kRevSize, 85}, {kRevMix, 45}, {kBloom, 65}, {kShimmer, 12}, {kEvoDepth, 20}, {kDream, 40},
                          {kVoices, 6},
                          {kWaterOn, 1}, {kWaterLvl, 80}, {kWaterScene, 0}, {kDropSrc, 0}, {kDropDens, 15},
                          {kDropNotes, 1}, {kSceneAmt, 60}, {kWaterBed, 2}, {kBedLvl, 45}, {kWaves, 70},
                          {kWavePer, 10.0f}, {kWaterWidth, 85}});
    prog("WTR Rain Garden", {{kMaster, -4.2f}, {kOsc1Wave, 0}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 6}, {kSpread, 75}, {kCutoff, 2500},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 3}, {kChordLvl, 30}, {kScale, 4},
                          {kStability, 100}, {kRevSize, 80}, {kRevMix, 40}, {kBloom, 60}, {kShimmer, 10},
                          {kEvoDepth, 15}, {kMemory, 20}, {kVoices, 6},
                          {kWaterOn, 1}, {kWaterLvl, 75}, {kWaterScene, 1}, {kDropSrc, 1}, {kDropDens, 30},
                          {kDropNotes, 1}, {kSceneAmt, 55}, {kWaterBed, 0}, {kWaterWidth, 80}});
    prog("WTR Cave Drips", {{kMaster, -8.7f}, {kOsc1Wave, 0}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kSubLevel, 25}, {kUnison, 2}, {kDetune, 6}, {kSpread, 60},
                          {kCutoff, 1200}, {kAttack, 4000}, {kRelease, 14000}, {kDroneVox, 1}, {kChordLvl, 25},
                          {kStability, 100}, {kRevSize, 95}, {kRevDamp, 60}, {kRevMix, 50}, {kBloom, 70},
                          {kEvoDepth, 10}, {kMemory, 25}, {kVoices, 6},
                          {kWaterOn, 1}, {kWaterLvl, 80}, {kWaterScene, 2}, {kDropSrc, 1}, {kDropDens, 35},
                          {kDropNotes, 1}, {kSceneAmt, 65}, {kWaterBed, 0}, {kAbyss, 20}, {kWaterWidth, 60}});
    prog("WTR Abyssal", {{kMaster, -9.1f}, {kOsc1Wave, 1}, {kOsc1Morph, 10}, {kOsc2Wave, 0}, {kOsc2Oct, -1},
                          {kOsc2Level, 45}, {kSubLevel, 35}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70},
                          {kCutoff, 900}, {kAttack, 5000}, {kRelease, 15000}, {kDroneVox, 1}, {kChordLvl, 25},
                          {kStability, 100}, {kRevSize, 95}, {kRevDamp, 65}, {kRevMix, 55}, {kBloom, 75},
                          {kEvoDepth, 15}, {kMemory, 30}, {kVoices, 6},
                          {kWaterOn, 1}, {kWaterLvl, 80}, {kWaterScene, 3}, {kWaterDepth, 85}, {kDropDens, 40},
                          {kDropNotes, 1}, {kSceneAmt, 50}, {kWaterBed, 0}, {kAbyss, 70}, {kSonar, 60},
                          {kSubmerge, 70}, {kWaterWidth, 70}});
    prog("WTR Ice Lake", {{kMaster, -9.4f}, {kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 6}, {kSpread, 85}, {kCutoff, 3500},
                          {kAir, 30}, {kAttack, 3500}, {kRelease, 14000}, {kDroneVox, 3}, {kChordLvl, 30},
                          {kStability, 100}, {kRevMode, 1}, {kShimInt, 0}, {kRevSize, 90}, {kRevMix, 50},
                          {kBloom, 75}, {kShimmer, 15}, {kEvoDepth, 15}, {kDream, 45}, {kVoices, 6},
                          {kWaterOn, 1}, {kWaterLvl, 75}, {kWaterScene, 4}, {kDropDens, 40}, {kDropNotes, 1},
                          {kSceneAmt, 40}, {kWaterBed, 1}, {kBedLvl, 20}, {kWaterWidth, 85}});

    // ---- 1.28: 41 more programs (100 in all). Each engine family gets an Init (the stage on at
    // its plain settings over Init Nebula), and the 1.25-1.27 features get their own families:
    // PLS = Pulse, ARP = Strum, SUB = Mono Bass. Master trims level-match them to Init Nebula
    // (tests/graintest.cpp levels: within +-1.5 dB, 3-note chord, 10-30 s, Pulse free at 120 BPM).
    // Inits.
    prog("GRN Init", {{kMaster, -6.5f}, {kGrainMix, 50}});
    prog("SYM Init", {{kMaster, -7.4f}, {kStrMix, 50}});
    prog("TEX Init", {{kMaster, -6.0f}, {kTexMix, 60}, {kTexSlot, (float)texSlotOf("01 Choir.wav")}});
    prog("WTR Init", {{kMaster, -6.0f}, {kWaterOn, 1}});
    prog("COL Init", {{kMaster, -5.7f}, {kVowel, 30}, {kFmtMix, 40}, {kResoMix, 15}});
    prog("STR Init", {{kMaster, -6.0f}, {kStarOn, 1}});
    prog("PLS Init", {{kMaster, -3.6f}, {kPulseAmt, 60}, {kPulseDiv, 10}});
    prog("ARP Init", {{kMaster, -6.0f}, {kDroneVox, 10}, {kChordLvl, 60}, {kStrumAmt, 80}});
    prog("SUB Init", {{kMaster, -6.0f}, {kSubLevel, 40}, {kMonoBass, 1}, {kMonoFreq, 120}});
    // PLS: Pulse.
    prog("PLS Heartbeat Nebula", {{kMaster, -5.3f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 9}, {kSpread, 75}, {kCutoff, 1800},
                          {kAttack, 2500}, {kRelease, 9000}, {kRevSize, 80}, {kRevMix, 45}, {kBloom, 60},
                          {kShimmer, 15}, {kEvoDepth, 20}, {kDream, 30},
                          {kPulseAmt, 55}, {kPulseDiv, 10}, {kPulseShape, 0}, {kPulseWidth, 50}});
    prog("PLS Tape Gate", {{kMaster, -2.8f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 50}, {kUnison, 5}, {kDetune, 14}, {kSpread, 80}, {kCutoff, 2600}, {kReso, 15},
                          {kAttack, 1500}, {kRelease, 8000}, {kDrive, 45}, {kWow, 25}, {kDlyDiv, 7}, {kDlyFb, 35},
                          {kDlyMix, 18}, {kRevSize, 70}, {kRevMix, 35}, {kEvoDepth, 25}, {kMemory, 30},
                          {kPulseAmt, 85}, {kPulseDiv, 4}, {kPulseShape, 1}, {kPulseWidth, 45}});
    prog("PLS Pluck Sequence", {{kMaster, 1.4f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70}, {kCutoff, 2400},
                          {kAttack, 1500}, {kRelease, 9000}, {kDroneVox, 9}, {kChordLvl, 50}, {kScale, 1},
                          {kDlyDiv, 9}, {kDlyFb, 45}, {kDlyMix, 22}, {kRevSize, 80}, {kRevMix, 40}, {kBloom, 55},
                          {kEvoDepth, 20},
                          {kPulseAmt, 90}, {kPulseDiv, 7}, {kPulseShape, 2}, {kPulseWidth, 40}});
    prog("PLS Pump Horizon", {{kMaster, -7.8f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Level, 45}, {kSubLevel, 30}, {kUnison, 6}, {kDetune, 16}, {kSpread, 90},
                          {kCutoff, 3000}, {kAttack, 2000}, {kRelease, 10000}, {kDroneVox, 3}, {kChordLvl, 35},
                          {kRevMode, 1}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 70}, {kShimmer, 20},
                          {kEvoDepth, 20}, {kMonoBass, 1}, {kMonoFreq, 110},
                          {kPulseAmt, 80}, {kPulseDiv, 10}, {kPulseShape, 3}, {kPulseWidth, 60}});
    prog("PLS Slow Breath", {{kMaster, -10.1f}, {kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 7}, {kSpread, 70}, {kCutoff, 2000}, {kAir, 45},
                          {kAttack, 4000}, {kRelease, 12000}, {kRevSize, 90}, {kRevMix, 55}, {kBloom, 75},
                          {kShimmer, 25}, {kEvoDepth, 20}, {kDream, 40},
                          {kPulseAmt, 45}, {kPulseDiv, 15}, {kPulseShape, 0}, {kPulseWidth, 50}});
    prog("PLS Ice Stutter", {{kMaster, -3.8f}, {kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 6}, {kSpread, 85}, {kCutoff, 3500}, {kAir, 30},
                          {kAttack, 2500}, {kRelease, 12000}, {kDroneVox, 3}, {kChordLvl, 30}, {kRevMode, 1},
                          {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70}, {kShimmer, 15}, {kEvoDepth, 15},
                          {kWaterOn, 1}, {kWaterLvl, 60}, {kWaterScene, 4}, {kDropDens, 35}, {kWaterBed, 1},
                          {kBedLvl, 20},
                          {kPulseAmt, 70}, {kPulseDiv, 4}, {kPulseShape, 2}, {kPulseWidth, 60}});
    prog("PLS Dub Chord", {{kMaster, 2.7f}, {kOsc1Wave, 2}, {kOsc1Morph, 25}, {kOsc2Wave, 1}, {kOsc2Oct, 0},
                          {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 10}, {kSpread, 60}, {kCutoff, 1600}, {kReso, 20},
                          {kAttack, 1200}, {kRelease, 9000}, {kDroneVox, 7}, {kChordLvl, 55}, {kScale, 1},
                          {kDrive, 30}, {kDlyDiv, 9}, {kDlyFb, 62}, {kDlyTone, 1800}, {kDlyMix, 30},
                          {kRevSize, 75}, {kRevMix, 35}, {kEvoDepth, 15}, {kMonoBass, 1}, {kMonoFreq, 150},
                          {kPulseAmt, 85}, {kPulseDiv, 12}, {kPulseShape, 2}, {kPulseWidth, 30}});
    // ARP: Strum (the chord tones step, the drone holds).
    prog("ARP Harp of Saturn", {{kMaster, -4.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 7}, {kSpread, 75}, {kCutoff, 2800},
                          {kAttack, 2500}, {kRelease, 12000}, {kDroneVox, 10}, {kChordLvl, 70}, {kVoicing, 1},
                          {kRevSize, 85}, {kRevMix, 50}, {kBloom, 65}, {kShimmer, 20}, {kEvoDepth, 15}, {kDream, 30},
                          {kStrumAmt, 85}, {kStrumMode, 0}, {kStrumDiv, 7}, {kStrumRing, 300}});
    prog("ARP Slow Strum", {{kMaster, -12.0f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 10}, {kSpread, 70}, {kCutoff, 1900},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 8}, {kChordLvl, 65}, {kVoicing, 2},
                          {kRevSize, 85}, {kRevMix, 50}, {kBloom, 70}, {kShimmer, 10}, {kEvoDepth, 20},
                          {kStrumAmt, 70}, {kStrumMode, 2}, {kStrumDiv, 13}, {kStrumRing, 600}});
    prog("ARP Music Box", {{kMaster, -3.0f}, {kOsc1Wave, 0}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 20}, {kUnison, 2}, {kDetune, 5}, {kSpread, 60}, {kCutoff, 4000}, {kAir, 50},
                          {kAttack, 1500}, {kRelease, 10000}, {kDroneVox, 11}, {kChordLvl, 80}, {kChordOct, 1},
                          {kRevSize, 80}, {kRevMix, 45}, {kBloom, 55}, {kShimmer, 25}, {kEvoDepth, 10},
                          {kStrumAmt, 95}, {kStrumMode, 0}, {kStrumDiv, 4}, {kStrumRing, 80}});
    prog("ARP Random Stars", {{kMaster, -8.1f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 8}, {kSpread, 85}, {kCutoff, 3200},
                          {kAttack, 2500}, {kRelease, 12000}, {kDroneVox, 9}, {kChordLvl, 65}, {kVoicing, 1},
                          {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 55}, {kBloom, 75}, {kShimmer, 30},
                          {kEvoDepth, 15}, {kDream, 40},
                          {kStrumAmt, 90}, {kStrumMode, 3}, {kStrumDiv, 7}, {kStrumRing, 150}});
    prog("ARP Glass Steps", {{kMaster, -12.0f}, {kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 6}, {kSpread, 75}, {kCutoff, 3600},
                          {kAttack, 2000}, {kRelease, 10000}, {kDroneVox, 12}, {kChordLvl, 65},
                          {kVowel, 60}, {kResoMix, 25}, {kResoDecay, 4.0f}, {kResoBright, 70},
                          {kRevSize, 85}, {kRevMix, 50}, {kBloom, 65}, {kShimmer, 15}, {kEvoDepth, 15},
                          {kStrumAmt, 85}, {kStrumMode, 1}, {kStrumDiv, 5}, {kStrumRing, 200}});
    prog("ARP Dark Pluck", {{kMaster, -7.9f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kSubLevel, 25}, {kUnison, 4}, {kDetune, 12}, {kSpread, 70},
                          {kCutoff, 1300}, {kReso, 20}, {kAttack, 2000}, {kRelease, 10000}, {kDroneVox, 7},
                          {kChordLvl, 70}, {kScale, 1}, {kDrive, 25}, {kDlyDiv, 9}, {kDlyFb, 40}, {kDlyMix, 18},
                          {kRevSize, 75}, {kRevMix, 40}, {kEvoDepth, 20}, {kMonoBass, 1}, {kMonoFreq, 140},
                          {kStrumAmt, 90}, {kStrumMode, 0}, {kStrumDiv, 7}, {kStrumRing, 100}});
    prog("ARP Rain Arp", {{kMaster, -4.1f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70}, {kCutoff, 2000},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 4}, {kChordLvl, 60},
                          {kRevSize, 80}, {kRevMix, 40}, {kBloom, 60}, {kShimmer, 8}, {kEvoDepth, 15},
                          {kWaterOn, 1}, {kWaterLvl, 60}, {kWaterScene, 1}, {kDropDens, 40}, {kDropNotes, 1},
                          {kWaterBed, 1}, {kBedLvl, 35},
                          {kStrumAmt, 80}, {kStrumMode, 3}, {kStrumDiv, 4}, {kStrumRing, 120}});
    prog("ARP Strings Harp", {{kMaster, -4.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, -1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 8}, {kSpread, 65}, {kCutoff, 1800},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 5}, {kChordLvl, 65}, {kTuning, 1},
                          {kRevSize, 80}, {kRevMix, 40}, {kBloom, 60}, {kEvoDepth, 15},
                          {kStrMix, 55}, {kStrDecay, 10.0f}, {kStrBright, 65}, {kStrSpread, 80},
                          {kStrumAmt, 80}, {kStrumMode, 0}, {kStrumDiv, 10}, {kStrumRing, 400}});
    // SUB: Mono Bass (deep drones that stay mono below Mono Freq).
    prog("SUB Deep Floor", {{kMaster, -2.5f}, {kOsc1Wave, 0}, {kOsc1Morph, 20}, {kOsc1Oct, -1}, {kOsc2Wave, 1},
                          {kOsc2Level, 30}, {kSubLevel, 45}, {kUnison, 4}, {kDetune, 12}, {kSpread, 90},
                          {kCutoff, 900}, {kAttack, 3000}, {kRelease, 12000}, {kRevSize, 80}, {kRevMix, 35},
                          {kBloom, 50}, {kShimmer, 5}, {kEvoDepth, 20}, {kMonoBass, 1}, {kMonoFreq, 100}});
    prog("SUB Club Drone", {{kMaster, -6.0f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc1Oct, -1}, {kOsc2Wave, 2},
                          {kOsc2Fine, 9}, {kOsc2Level, 45}, {kSubLevel, 35}, {kUnison, 6}, {kDetune, 18},
                          {kSpread, 95}, {kCutoff, 1500}, {kReso, 15}, {kAttack, 1500}, {kRelease, 8000},
                          {kDrive, 35}, {kRevSize, 70}, {kRevMix, 30}, {kEvoDepth, 25}, {kMonoBass, 1},
                          {kMonoFreq, 160}, {kPulseAmt, 35}, {kPulseDiv, 10}, {kPulseShape, 3}, {kPulseWidth, 50}});
    prog("SUB Vinyl Night", {{kMaster, -4.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc1Oct, -1}, {kOsc2Wave, 0},
                          {kOsc2Level, 35}, {kSubLevel, 30}, {kUnison, 3}, {kDetune, 10}, {kSpread, 80},
                          {kCutoff, 1100}, {kAttack, 3000}, {kRelease, 10000}, {kWow, 35}, {kDrift, 40},
                          {kMemory, 45}, {kDrive, 25}, {kRevSize, 75}, {kRevMix, 40}, {kEvoDepth, 20},
                          {kMonoBass, 1}, {kMonoFreq, 200}});
    prog("SUB Pressure Wave", {{kMaster, -8.5f}, {kOsc1Wave, 2}, {kOsc1Morph, 50}, {kOsc1Oct, -1}, {kOsc2Wave, 1},
                          {kOsc2Oct, 1}, {kOsc2Level, 30}, {kSubLevel, 40}, {kUnison, 5}, {kDetune, 14},
                          {kSpread, 85}, {kCutoff, 1700}, {kAttack, 2000}, {kRelease, 10000}, {kDroneVox, 1},
                          {kChordLvl, 35}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 65}, {kEvoDepth, 20},
                          {kMonoBass, 1}, {kMonoFreq, 120},
                          {kPulseAmt, 70}, {kPulseDiv, 13}, {kPulseShape, 3}, {kPulseWidth, 70}});
    prog("SUB Earth Choir", {{kMaster, -9.5f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc1Oct, -1}, {kOsc2Wave, 2},
                          {kOsc2Level, 35}, {kSubLevel, 35}, {kUnison, 5}, {kDetune, 12}, {kSpread, 85},
                          {kCutoff, 2400}, {kAttack, 4000}, {kRelease, 12000}, {kDroneVox, 3}, {kChordLvl, 40},
                          {kVowel, 40}, {kVowelMove, 30}, {kFmtMix, 45}, {kRevMode, 1}, {kRevSize, 90},
                          {kRevMix, 50}, {kBloom, 70}, {kShimmer, 10}, {kEvoDepth, 20}, {kMonoBass, 1},
                          {kMonoFreq, 90}});
    // The mood families with the new features.
    prog("COS Pulsar", {{kMaster, -6.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 5}, {kDetune, 12}, {kSpread, 90}, {kCutoff, 2500},
                          {kAttack, 4000}, {kRelease, 14000}, {kDroneVox, 2}, {kChordLvl, 35}, {kRevMode, 1},
                          {kRevSize, 95}, {kRevMix, 55}, {kBloom, 85}, {kShimmer, 35}, {kEvoDepth, 25}, {kDream, 45},
                          {kPulseAmt, 50}, {kPulseDiv, 13}, {kPulseShape, 0}, {kPulseWidth, 50}});
    prog("COS Quasar Arp", {{kMaster, -10.8f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 5}, {kDetune, 12}, {kSpread, 90}, {kCutoff, 2800},
                          {kAttack, 3500}, {kRelease, 14000}, {kDroneVox, 9}, {kChordLvl, 60}, {kVoicing, 2},
                          {kRevMode, 1}, {kRevSize, 95}, {kRevMix, 55}, {kBloom, 80}, {kShimmer, 30}, {kEvoDepth, 20},
                          {kStrumAmt, 75}, {kStrumMode, 2}, {kStrumDiv, 9}, {kStrumRing, 400}});
    prog("DRM Lullaby Arp", {{kMaster, -8.7f}, {kOsc1Wave, 0}, {kOsc1Morph, 40}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 7}, {kSpread, 70}, {kCutoff, 2400}, {kAir, 45},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 11}, {kChordLvl, 65}, {kRevSize, 85},
                          {kRevMix, 50}, {kBloom, 70}, {kShimmer, 25}, {kEvoDepth, 15}, {kDream, 50},
                          {kStrumAmt, 75}, {kStrumMode, 2}, {kStrumDiv, 10}, {kStrumRing, 300}});
    prog("DRM Pulse Clouds", {{kMaster, -8.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 5}, {kDetune, 10}, {kSpread, 85}, {kCutoff, 2200}, {kAir, 40},
                          {kAttack, 4000}, {kRelease, 12000}, {kRevSize, 90}, {kRevMix, 55}, {kBloom, 75},
                          {kShimmer, 20}, {kEvoDepth, 25}, {kDream, 45},
                          {kGrainMix, 35}, {kGrainSize, 180}, {kGrainDens, 12}, {kGrainSpray, 40}, {kGrainSprd, 80},
                          {kPulseAmt, 40}, {kPulseDiv, 12}, {kPulseShape, 0}, {kPulseWidth, 40}});
    prog("MEL Broken Radio", {{kMaster, -5.3f}, {kOsc1Wave, 2}, {kOsc1Morph, 50}, {kOsc2Wave, 2}, {kOsc2Fine, -8},
                          {kOsc2Level, 40}, {kUnison, 3}, {kDetune, 14}, {kSpread, 60}, {kNoiseLevel, 12},
                          {kNoiseTone, 2500}, {kCutoff, 1400}, {kReso, 25}, {kAttack, 2000}, {kRelease, 9000},
                          {kWow, 40}, {kDrift, 45}, {kMemory, 55}, {kDrive, 40}, {kDlyDiv, 7}, {kDlyFb, 45},
                          {kDlyMix, 20}, {kRevSize, 70}, {kRevMix, 35}, {kEvoDepth, 30},
                          {kPulseAmt, 65}, {kPulseDiv, 4}, {kPulseShape, 1}, {kPulseWidth, 70}});
    prog("MEL Strummed Letter", {{kMaster, -7.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Fine, -5}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 12}, {kSpread, 65},
                          {kCutoff, 1500}, {kAttack, 2500}, {kRelease, 10000}, {kWow, 30}, {kDrift, 35},
                          {kMemory, 40}, {kDroneVox, 8}, {kChordLvl, 60}, {kScale, 1}, {kRevSize, 80},
                          {kRevMix, 45}, {kBloom, 55}, {kEvoDepth, 20},
                          {kStrumAmt, 70}, {kStrumMode, 1}, {kStrumDiv, 13}, {kStrumRing, 500}});
    prog("ABY Sonar Pulse", {{kMaster, -4.1f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc1Oct, -1}, {kOsc2Wave, 1},
                          {kOsc2Level, 30}, {kSubLevel, 35}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80},
                          {kCutoff, 900}, {kAttack, 4000}, {kRelease, 14000}, {kRevSize, 90}, {kRevDamp, 70},
                          {kRevMix, 50}, {kBloom, 60}, {kEvoDepth, 20},
                          {kWaterOn, 1}, {kWaterLvl, 60}, {kWaterScene, 2}, {kWaterDepth, 70}, {kAbyss, 40},
                          {kSonar, 40}, {kWaterBed, 1}, {kBedLvl, 25}, {kMonoBass, 1}, {kMonoFreq, 110},
                          {kPulseAmt, 55}, {kPulseDiv, 15}, {kPulseShape, 3}, {kPulseWidth, 80}});
    prog("ABY Deep Strum", {{kMaster, -7.7f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc1Oct, -1}, {kOsc2Wave, 1},
                          {kOsc2Level, 35}, {kSubLevel, 30}, {kUnison, 4}, {kDetune, 12}, {kSpread, 80},
                          {kCutoff, 1200}, {kAttack, 3500}, {kRelease, 12000}, {kDroneVox, 7}, {kChordLvl, 65},
                          {kScale, 3}, {kRevSize, 90}, {kRevDamp, 65}, {kRevMix, 50}, {kBloom, 65}, {kEvoDepth, 20},
                          {kMonoBass, 1}, {kMonoFreq, 130},
                          {kStrumAmt, 75}, {kStrumMode, 0}, {kStrumDiv, 13}, {kStrumRing, 500}});
    prog("FRZ Crystal Arp", {{kMaster, -10.3f}, {kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 20}, {kUnison, 3}, {kDetune, 5}, {kSpread, 85}, {kCutoff, 4200}, {kAir, 55},
                          {kAttack, 2500}, {kRelease, 14000}, {kDroneVox, 12}, {kChordLvl, 70}, {kChordOct, 1},
                          {kRevMode, 1}, {kRevSize, 95}, {kRevMix, 55}, {kBloom, 80}, {kShimmer, 30}, {kEvoDepth, 10},
                          {kStrumAmt, 85}, {kStrumMode, 0}, {kStrumDiv, 5}, {kStrumRing, 250}});
    prog("FRZ Frozen Pulse", {{kMaster, -4.0f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 4}, {kDetune, 6}, {kSpread, 85}, {kCutoff, 3800},
                          {kAttack, 3500}, {kRelease, 14000}, {kStability, 100}, {kRevMode, 1}, {kRevSize, 95},
                          {kRevMix, 60}, {kBloom, 85}, {kShimmer, 30}, {kEvoDepth, 10}, {kDream, 40},
                          {kPulseAmt, 60}, {kPulseDiv, 7}, {kPulseShape, 2}, {kPulseWidth, 70}});
    prog("GRN Pulse Grain", {{kMaster, -1.2f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 9}, {kSpread, 80}, {kCutoff, 2600},
                          {kAttack, 2500}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 35}, {kRevSize, 85},
                          {kRevMix, 45}, {kBloom, 65}, {kShimmer, 15}, {kEvoDepth, 20},
                          {kGrainMix, 55}, {kGrainSize, 90}, {kGrainDens, 18}, {kGrainPitch, 1}, {kGrainSpray, 50},
                          {kGrainSprd, 85},
                          {kPulseAmt, 70}, {kPulseDiv, 4}, {kPulseShape, 2}, {kPulseWidth, 50}});
    prog("TEX Choir Steps", {{kMaster, -7.9f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70}, {kCutoff, 3000},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 10}, {kChordLvl, 55}, {kRevSize, 85},
                          {kRevMix, 45}, {kBloom, 70}, {kShimmer, 10}, {kEvoDepth, 15},
                          {kTexMix, 55}, {kTexSlot, (float)texSlotOf("01 Choir.wav")}, {kTexPitch, 1}, {kTexScan, 20},
                          {kTexGrain, 450}, {kTexTone, 45}, {kTexWidth, 75},
                          {kStrumAmt, 70}, {kStrumMode, 2}, {kStrumDiv, 10}, {kStrumRing, 350}});

    // ---- 1.31: FLT = the multimode voice filter (Flt Mode, filter 2, Flt Route, Flt FM). Master
    // trims level-match them to Init Nebula like the 1.28 bank (tests/flttest.cpp levels).
    prog("FLT Init", {{kMaster, -3.0f}, {kFlt2Mode, 2}, {kFlt2Oct, 1.0f}, {kFlt2Reso, 40}, {kFltRoute, 1}});
    prog("FLT Comb Cathedral", {{kMaster, -7.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 7}, {kSpread, 75}, {kCutoff, 220}, {kReso, 55},
                          {kLfoRate, 0.05f}, {kLfoDepth, 20}, {kAttack, 3000}, {kRelease, 12000}, {kRevSize, 90},
                          {kRevMix, 50}, {kBloom, 70}, {kShimmer, 10}, {kEvoDepth, 20},
                          {kFltMode, 4}});
    prog("FLT Vowel Twins", {{kMaster, -2.1f}, {kOsc1Wave, 2}, {kOsc1Morph, 10}, {kOsc2Wave, 2}, {kOsc2Fine, 9},
                          {kOsc2Level, 60}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 650}, {kReso, 55},
                          {kLfoRate, 0.07f}, {kLfoDepth, 25}, {kAttack, 2500}, {kRelease, 10000}, {kRevSize, 80},
                          {kRevMix, 40}, {kBloom, 60}, {kEvoDepth, 25}, {kDream, 25},
                          {kFltMode, 1}, {kFlt2Mode, 2}, {kFlt2Oct, 1.7f}, {kFlt2Reso, 60}, {kFltRoute, 1}});
    prog("FLT Notch Drift", {{kMaster, -9.8f}, {kOsc1Wave, 2}, {kOsc1Morph, 50}, {kOsc2Wave, 3}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 5}, {kDetune, 12}, {kSpread, 85}, {kCutoff, 1200}, {kReso, 30},
                          {kLfoRate, 0.04f}, {kLfoDepth, 60}, {kAttack, 3000}, {kRelease, 12000}, {kRevSize, 85},
                          {kRevMix, 45}, {kBloom, 65}, {kShimmer, 15}, {kEvoDepth, 20}, {kMemory, 20},
                          {kFltMode, 3}, {kFlt2Mode, 1}, {kFlt2Oct, 2.0f}, {kFlt2Reso, 20}});
    prog("FLT FM Growl", {{kMaster, -4.2f}, {kOsc1Wave, 2}, {kOsc2Wave, 2}, {kOsc2Oct, -1}, {kOsc2Level, 50},
                          {kSubLevel, 30}, {kUnison, 3}, {kDetune, 6}, {kSpread, 60}, {kCutoff, 500}, {kReso, 45},
                          {kAttack, 2000}, {kRelease, 9000}, {kDrive, 25}, {kRevSize, 75}, {kRevMix, 35},
                          {kBloom, 50}, {kEvoDepth, 25},
                          {kFltFm, 55}, {kFlt2Mode, 3}, {kFlt2Oct, -2.5f}, {kFltRoute, 0}});

    // ---- 1.32: SHM = shimmer intervals for Classic, Shim Blend, Reverse / Swell. Level-matched
    // to Init Nebula (tests/shimtest.cpp levels).
    prog("SHM Init", {{kMaster, -6.0f}, {kShimmer, 35}, {kShimBlend, 50}});
    prog("SHM Fifth Heaven", {{kMaster, -8.7f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 4}, {kDetune, 8}, {kSpread, 80}, {kCutoff, 2600},
                          {kAttack, 3000}, {kRelease, 12000}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70},
                          {kShimmer, 40}, {kShimInt, 1}, {kEvoDepth, 20}, {kDream, 25}});
    prog("SHM Reverse Cathedral", {{kMaster, -9.7f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kUnison, 3}, {kDetune, 9}, {kSpread, 75}, {kCutoff, 1800},
                          {kAttack, 2500}, {kRelease, 12000}, {kRevSize, 95}, {kRevMix, 55}, {kBloom, 80},
                          {kShimmer, 45}, {kEvoDepth, 20}, {kShimMode, 1}});
    prog("SHM Swell Choir", {{kMaster, -11.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Fine, 8},
                          {kOsc2Level, 55}, {kUnison, 5}, {kDetune, 12}, {kSpread, 85}, {kCutoff, 2400},
                          {kAttack, 1200}, {kRelease, 10000}, {kDroneVox, 3}, {kChordLvl, 35}, {kRevMode, 1},
                          {kShimInt, 2}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 75}, {kShimmer, 40}, {kEvoDepth, 20},
                          {kShimBlend, 40}, {kShimMode, 2}});
    prog("SHM Undertow", {{kMaster, -8.7f}, {kOsc1Wave, 1}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kSubLevel, 30}, {kUnison, 3}, {kDetune, 7}, {kSpread, 70}, {kCutoff, 1500},
                          {kAttack, 3000}, {kRelease, 14000}, {kRevSize, 95}, {kRevDamp, 55}, {kRevMix, 55},
                          {kBloom, 70}, {kShimmer, 45}, {kShimInt, 3}, {kEvoDepth, 15}, {kMemory, 25},
                          {kShimBlend, 35}, {kShimMode, 3}});

    // ---- 1.33: SBH = subharmonics (Sub1 / Sub2 Div, Level), PLY = Pulse / Strum polyrhythms.
    // Level-matched to Init Nebula (tests/subtest.cpp levels).
    prog("SBH Init", {{kMaster, -6.8f}, {kSubh1Lvl, 60}, {kSubh2Lvl, 40}});
    prog("SBH Undertone Choir", {{kMaster, -11.4f}, {kOsc1Wave, 2}, {kOsc1Morph, 15}, {kOsc2Wave, 2}, {kOsc2Semi, 0},
                          {kOsc2Fine, 7}, {kOsc2Level, 50}, {kUnison, 4}, {kDetune, 9}, {kSpread, 80}, {kCutoff, 1500},
                          {kReso, 25}, {kAttack, 3000}, {kRelease, 12000}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 65},
                          {kShimmer, 10}, {kEvoDepth, 20},
                          {kSubh1Div, 1}, {kSubh1Lvl, 70}, {kSubh2Div, 3}, {kSubh2Lvl, 55}});
    prog("SBH Rhythm Divider", {{kMaster, -7.4f}, {kOsc1Wave, 2}, {kOsc2Wave, 3}, {kOsc2Oct, -1}, {kOsc2Level, 35},
                          {kSubLevel, 30}, {kUnison, 2}, {kDetune, 5}, {kSpread, 60}, {kCutoff, 900}, {kReso, 40},
                          {kAttack, 800}, {kRelease, 8000}, {kDrive, 30}, {kRevSize, 70}, {kRevMix, 35}, {kDlyMix, 25},
                          {kEvoDepth, 20},
                          {kSubh1Div, 10}, {kSubh1Lvl, 80}, {kSubh2Div, 14}, {kSubh2Lvl, 70}});
    prog("PLY Three Over Two", {{kMaster, -3.5f}, {kOsc1Wave, 1}, {kOsc1Morph, 35}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 8}, {kSpread, 80}, {kCutoff, 2400},
                          {kAttack, 2000}, {kRelease, 10000}, {kDroneVox, 10}, {kChordLvl, 60}, {kRevSize, 85},
                          {kRevMix, 45}, {kBloom, 65}, {kShimmer, 12}, {kEvoDepth, 15},
                          {kPulseAmt, 60}, {kPulseDiv, 7}, {kPulseShape, 2}, {kPulseWidth, 50}, {kPulsePoly, 1},
                          {kStrumAmt, 80}, {kStrumDiv, 10}, {kStrumRing, 150}});
    prog("PLY Five Four Harp", {{kMaster, -8.0f}, {kOsc1Wave, 0}, {kOsc1Morph, 40}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 6}, {kSpread, 85}, {kCutoff, 3200},
                          {kAttack, 2500}, {kRelease, 12000}, {kDroneVox, 12}, {kChordLvl, 70}, {kRevMode, 1},
                          {kRevSize, 90}, {kRevMix, 50}, {kBloom, 75}, {kShimmer, 15}, {kEvoDepth, 15},
                          {kPulseAmt, 40}, {kPulseDiv, 10}, {kPulseShape, 0}, {kPulseWidth, 50},
                          {kStrumAmt, 90}, {kStrumMode, 2}, {kStrumDiv, 7}, {kStrumRing, 250}, {kStrumPoly, 3}});

    // ---- 1.34: XFM = Cross FM (the voices modulate each other). Play them with chords: every
    // note is a voice. Level-matched to Init Nebula (tests/xfmtest.cpp levels).
    prog("XFM Init", {{kMaster, -6.0f}, {kXfmAmt, 35}});
    prog("XFM Lyra Storm", {{kMaster, -9.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Semi, 0},
                          {kOsc2Fine, 6}, {kOsc2Level, 55}, {kUnison, 2}, {kDetune, 6}, {kSpread, 70}, {kCutoff, 2800},
                          {kReso, 20}, {kAttack, 1500}, {kRelease, 9000}, {kDrive, 35}, {kDlyMix, 25}, {kDlyFb, 55},
                          {kRevSize, 85}, {kRevMix, 45}, {kBloom, 60}, {kEvoDepth, 25},
                          {kXfmAmt, 70}, {kXfmMode, 0}, {kXfmTone, 45}});
    prog("XFM Chain Drone", {{kMaster, -8.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 10}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 8}, {kSpread, 80}, {kCutoff, 1800}, {kReso, 20},
                          {kAttack, 3000}, {kRelease, 12000}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70},
                          {kShimmer, 10}, {kEvoDepth, 20}, {kMemory, 20},
                          {kXfmAmt, 50}, {kXfmMode, 1}, {kXfmTone, 70}});
    prog("XFM Self Bells", {{kMaster, -9.4f}, {kOsc1Wave, 0}, {kOsc2Wave, 0}, {kOsc2Oct, 1}, {kOsc2Semi, 7},
                          {kOsc2Fine, 0}, {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 4}, {kSpread, 75}, {kCutoff, 6000},
                          {kAttack, 40}, {kRelease, 7000}, {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70},
                          {kShimmer, 15}, {kEvoDepth, 15},
                          {kXfmAmt, 60}, {kXfmMode, 2}, {kXfmTone, 80}});
    prog("XFM Iron Choir", {{kMaster, -10.1f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 2}, {kOsc2Fine, 9},
                          {kOsc2Level, 50}, {kSubLevel, 25}, {kUnison, 4}, {kDetune, 11}, {kSpread, 85}, {kCutoff, 1400},
                          {kReso, 30}, {kAttack, 3500}, {kRelease, 14000}, {kRevSize, 95}, {kRevDamp, 55}, {kRevMix, 55},
                          {kBloom, 75}, {kEvoDepth, 20}, {kMemory, 35},
                          {kXfmAmt, 85}, {kXfmMode, 0}, {kXfmTone, 20}});

    // ---- 1.35: ENV = the full amp envelope (Decay / Sustain / Atk and Rel Curve). Level-matched
    // to Init Nebula with a held chord (tests/envtest.cpp levels).
    prog("ENV Init", {{kMaster, -1.7f}, {kAttack, 20}, {kAmpDecay, 3000}, {kAmpSus, 60}});
    prog("ENV Swell Choir", {{kMaster, -10.1f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 50}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 1600}, {kReso, 15},
                          {kAttack, 8000}, {kAtkCurve, 100}, {kRelease, 12000}, {kRelCurve, 60}, {kRevSize, 90},
                          {kRevMix, 50}, {kBloom, 70}, {kEvoDepth, 20}, {kDream, 30}});
    prog("ENV Bowed Glass", {{kMaster, -1.2f}, {kOsc1Wave, 1}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 40}, {kUnison, 2}, {kDetune, 5}, {kSpread, 70}, {kCutoff, 3500}, {kReso, 20},
                          {kAttack, 1200}, {kAtkCurve, 50}, {kAmpDecay, 5000}, {kAmpSus, 55}, {kRelease, 8000},
                          {kRelCurve, 30}, {kRevMode, 1}, {kRevSize, 85}, {kRevMix, 45}, {kShimmer, 20}, {kEvoDepth, 15}});
    prog("ENV Pluck Harp", {{kMaster, 2.5f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 2}, {kDetune, 6}, {kSpread, 75}, {kCutoff, 2500}, {kReso, 15},
                          {kAttack, 3}, {kAtkCurve, -60}, {kAmpDecay, 1500}, {kAmpSus, 45}, {kRelease, 4000},
                          {kRelCurve, -40}, {kDroneVox, 10}, {kChordLvl, 60}, {kDlyMix, 30}, {kDlyFb, 45},
                          {kRevSize, 80}, {kRevMix, 50}, {kStrumAmt, 80}, {kStrumDiv, 7}, {kStrumRing, 250}});
    prog("ENV Breath Fade", {{kMaster, -8.1f}, {kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 1}, {kOsc2Level, 40},
                          {kUnison, 3}, {kDetune, 7}, {kSpread, 80}, {kCutoff, 1900}, {kNoiseLevel, 20},
                          {kAttack, 4000}, {kAtkCurve, 75}, {kRelease, 20000}, {kRelCurve, 100}, {kMemory, 30},
                          {kRevSize, 90}, {kRevMix, 55}, {kBloom, 65}, {kEvoDepth, 15}});

    // ---- 1.36: the gaps closed. Water Sync, and LFOs on the Colour / Texture / Water / Pulse
    // destinations. Level-matched to Init Nebula with a held chord (tests/gaptest.cpp levels).
    prog("WTR Sync Drops", {{kMaster, -8.7f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70}, {kCutoff, 1800},
                          {kAttack, 3000}, {kRelease, 10000}, {kDroneVox, 1}, {kChordLvl, 30}, {kStability, 95},
                          {kRevSize, 80}, {kRevMix, 40}, {kBloom, 60}, {kShimmer, 8}, {kEvoDepth, 15}, {kDream, 30},
                          {kVoices, 6}, {kScale, 5}, {kDlyMix, 22}, {kDlyFb, 35},
                          {kWaterOn, 1}, {kWaterLvl, 75}, {kWaterScene, 0}, {kDropSrc, 1}, {kDropDens, 60},
                          {kDropNotes, 1}, {kSceneAmt, 45}, {kWaterBed, 1}, {kBedLvl, 35}, {kWaterWidth, 75},
                          {kWaterSync, 2}});
    prog("MOV Vowel Tide", {{kMaster, -9.7f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 45}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 2600},
                          {kAttack, 3000}, {kRelease, 10000}, {kRevMode, 1}, {kRevSize, 85}, {kRevMix, 48},
                          {kBloom, 65}, {kEvoDepth, 15}, {kVowel, 30}, {kFmtMix, 45}, {kResoMix, 10},
                          {kLfo2Shape, 0}, {kLfo2Rate, 0.05f}, {kLfo3Shape, 5}, {kLfo3Rate, 0.02f},
                          {kM1Src, 2}, {kM1Dst, Move::kVowel}, {kM1Amt, 60},
                          {kM2Src, 3}, {kM2Dst, Move::kFmtMix}, {kM2Amt, 35}});
    prog("TEX Scan Drift", {{kMaster, -7.7f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 8}, {kSpread, 70}, {kCutoff, 3200},
                          {kAir, 40}, {kAttack, 3500}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 30},
                          {kStability, 95}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 70}, {kShimmer, 10},
                          {kEvoDepth, 15}, {kDream, 40}, {kVoices, 6},
                          {kTexMix, 55}, {kTexSlot, (float)texSlotOf("01 Choir.wav")}, {kTexPitch, 1}, {kTexScan, 20},
                          {kTexPos, 10}, {kTexGrain, 450}, {kTexTone, 45}, {kTexWidth, 75},
                          {kLfo2Shape, 5}, {kLfo2Rate, 0.03f}, {kLfo3Shape, 0}, {kLfo3Rate, 0.011f},
                          {kM1Src, 2}, {kM1Dst, Move::kTexScan}, {kM1Amt, 50},
                          {kM2Src, 3}, {kM2Dst, Move::kTexMix}, {kM2Amt, 40}});
    prog("PLS Breathing Gate", {{kMaster, -3.0f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 9}, {kSpread, 75}, {kCutoff, 2000},
                          {kAttack, 2000}, {kRelease, 9000}, {kRevSize, 80}, {kRevMix, 45}, {kBloom, 60},
                          {kEvoDepth, 15}, {kPulseAmt, 35}, {kPulseDiv, 10}, {kPulseShape, 1}, {kPulseWidth, 55},
                          {kLfo2Shape, 0}, {kLfo2Rate, 0.06f},
                          {kM1Src, 2}, {kM1Dst, Move::kPulse}, {kM1Amt, 50}});

    // ---- 1.37: the new mod sources. Level-matched to Init Nebula (tests/srctest.cpp levels).
    prog("MOV Strange Attractor", {{kMaster, -10.5f}, {kOsc1Wave, 2}, {kOsc1Morph, 25}, {kOsc2Wave, 1}, {kOsc2Fine, 6},
                          {kOsc2Level, 45}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 1500}, {kReso, 35},
                          {kAttack, 3000}, {kRelease, 10000}, {kRevSize, 85}, {kRevMix, 48}, {kBloom, 65},
                          {kEvoDepth, 10}, {kChaosRate, 0.15f},
                          {kM1Src, Move::kSrcChaos}, {kM1Dst, Move::kCutoff}, {kM1Amt, 55},
                          {kM2Src, Move::kSrcChaos}, {kM2Dst, Move::kPan}, {kM2Amt, 40}});
    prog("MOV Wandering Choir", {{kMaster, -9.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 12}, {kSpread, 85}, {kCutoff, 2400},
                          {kAttack, 3500}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 35}, {kRevMode, 1},
                          {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70}, {kEvoDepth, 10}, {kWalkRate, 0.08f},
                          {kVlfoRate, 4.5f}, {kM1Src, Move::kSrcVlfo}, {kM1Dst, Move::kPitch}, {kM1Amt, 6},
                          {kM2Src, Move::kSrcWalk}, {kM2Dst, Move::kDetune}, {kM2Amt, 45},
                          {kM3Src, Move::kSrcWalk}, {kM3Dst, Move::kShimmer}, {kM3Amt, 35}});
    prog("MOV Breathing Space", {{kMaster, -11.9f}, {kOsc1Wave, 2}, {kOsc1Morph, 15}, {kOsc2Wave, 2}, {kOsc2Fine, 8},
                          {kOsc2Level, 50}, {kUnison, 3}, {kDetune, 9}, {kSpread, 75}, {kCutoff, 2000},
                          {kAttack, 1500}, {kRelease, 9000}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 60},
                          {kEvoDepth, 15}, {kFollowTime, 900.0f}, {kFollowGain, 55},
                          {kM1Src, Move::kSrcFollow}, {kM1Dst, Move::kRevSend}, {kM1Amt, 60},
                          {kM2Src, Move::kSrcFollow}, {kM2Dst, Move::kShimmer}, {kM2Amt, 40}});
    prog("MOV Voice Swarm", {{kMaster, -10.4f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kUnison, 2}, {kDetune, 5}, {kSpread, 80}, {kCutoff, 2600},
                          {kAttack, 2500}, {kRelease, 10000}, {kDroneVox, 3}, {kChordLvl, 40}, {kRevSize, 85},
                          {kRevMix, 48}, {kBloom, 65}, {kEvoDepth, 10}, {kVlfoRate, 0.35f}, {kVlfoShape, 1},
                          {kM1Src, Move::kSrcVlfo}, {kM1Dst, Move::kPitch}, {kM1Amt, 10}});

    // ---- 1.38: macros. The macros start at 0 (the program's own sound, level-matched like Init);
    // turn Macro 1-4 to play the routes.
    prog("MAC Init", {{kMaster, -6.0f},
                          {kMac1DstA, Move::kRevSend}, {kMac1DstA + 1, 60}, {kMac1DstA + 2, Move::kShimmer}, {kMac1DstA + 3, 50},
                          {kMac1DstA + 4, Move::kCutoff}, {kMac1DstA + 5, 25},
                          {kMac1DstA + 6, Move::kCutoff}, {kMac1DstA + 7, -50}, {kMac1DstA + 8, Move::kReso}, {kMac1DstA + 9, 40},
                          {kMac1DstA + 12, Move::kDetune}, {kMac1DstA + 13, 50}, {kMac1DstA + 14, Move::kWidth}, {kMac1DstA + 15, 60},
                          {kMac1DstA + 18, Move::kFmtMix}, {kMac1DstA + 19, 70}, {kMac1DstA + 20, Move::kVowel}, {kMac1DstA + 21, 50},
                          {kMac1DstA + 22, Move::kGrainMix}, {kMac1DstA + 23, 50}});
    prog("MAC Dawn Ritual", {{kMaster, -7.7f}, {kOsc1Wave, 1}, {kOsc1Morph, 35}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 9}, {kSpread, 80}, {kCutoff, 1400},
                          {kAttack, 3000}, {kRelease, 11000}, {kDroneVox, 1}, {kChordLvl, 35}, {kRevMode, 1},
                          {kRevSize, 85}, {kRevMix, 45}, {kBloom, 65}, {kEvoDepth, 15},
                          {kMac1DstA, Move::kCutoff}, {kMac1DstA + 1, 70}, {kMac1DstA + 2, Move::kShimmer}, {kMac1DstA + 3, 60},
                          {kMac1DstA + 4, Move::kRevSend}, {kMac1DstA + 5, 40},
                          {kMac1DstA + 6, Move::kStrMix}, {kMac1DstA + 7, 60}, {kMac1DstA + 8, Move::kStrBright}, {kMac1DstA + 9, 40},
                          {kMac1DstA + 12, Move::kTexScan}, {kMac1DstA + 13, 40}, {kMac1DstA + 14, Move::kTexMix}, {kMac1DstA + 15, 60},
                          {kMac1DstA + 18, Move::kPulse}, {kMac1DstA + 19, 80}, {kMac1DstA + 20, Move::kDlyFb}, {kMac1DstA + 21, 40}});
    prog("MAC Storm Front", {{kMaster, -9.3f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 3}, {kOsc2Fine, 9},
                          {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 11}, {kSpread, 85}, {kCutoff, 1200}, {kReso, 30},
                          {kAttack, 2000}, {kRelease, 9000}, {kDrive, 35}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70},
                          {kEvoDepth, 20},
                          {kMac1DstA, Move::kCutoff}, {kMac1DstA + 1, 80}, {kMac1DstA + 2, Move::kReso}, {kMac1DstA + 3, 40},
                          {kMac1DstA + 4, Move::kDetune}, {kMac1DstA + 5, 40},
                          {kMac1DstA + 6, Move::kDlyFb}, {kMac1DstA + 7, 70}, {kMac1DstA + 8, Move::kRevSend}, {kMac1DstA + 9, 60},
                          {kMac1DstA + 12, Move::kGrainMix}, {kMac1DstA + 13, 70}, {kMac1DstA + 14, Move::kGrainDens}, {kMac1DstA + 15, 50},
                          {kMac1DstA + 18, Move::kPitch}, {kMac1DstA + 19, -6}, {kMac1DstA + 20, Move::kWidth}, {kMac1DstA + 21, 80}});

    // ---- 1.39: chord progressions (the first chord is the one you play: level-matched like Init).
    prog("PRG Init", {{kMaster, -6.9f}, {kProgPat, 2}, {kProgBars, 1}, {kProgGlide, 1500}});
    prog("PRG Pop Drone", {{kMaster, -9.0f}, {kOsc1Wave, 2}, {kOsc1Morph, 25}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 2400},
                          {kAttack, 2500}, {kRelease, 9000}, {kDroneVox, 3}, {kChordLvl, 45}, {kRevMode, 1},
                          {kRevSize, 85}, {kRevMix, 45}, {kBloom, 65}, {kEvoDepth, 10},
                          {kProgPat, 3}, {kProgBars, 1}, {kProgGlide, 2500}});
    prog("PRG Minor Saga", {{kMaster, -8.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 40}, {kUnison, 3}, {kDetune, 9}, {kSpread, 75}, {kCutoff, 1800},
                          {kAttack, 3000}, {kRelease, 11000}, {kScale, 1}, {kRoot, 9}, {kDroneVox, 7},
                          {kChordLvl, 40}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70}, {kShimmer, 20},
                          {kEvoDepth, 15}, {kProgPat, 5}, {kProgBars, 2}, {kProgGlide, 4000}});
    prog("PRG Circle Bells", {{kMaster, -9.4f}, {kOsc1Wave, 0}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 7}, {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 5}, {kSpread, 70}, {kCutoff, 4000},
                          {kAttack, 1200}, {kRelease, 8000}, {kScale, 4}, {kRoot, 2}, {kDroneVox, 1},
                          {kChordLvl, 35}, {kRevMode, 1}, {kRevSize, 85}, {kRevMix, 50}, {kShimmer, 25},
                          {kEvoDepth, 10}, {kProgPat, 7}, {kProgBars, 0}, {kProgGlide, 600}});

    // ---- 1.40: looper. Loop / LOOP REC are yours (a program never starts or stops the loop); these
    // set how a take plays back. Without a take they are their base sound (level-matched like Init).
    prog("LOOP Init", {{kMaster, -6.0f}, {kLoopBars, 1}, {kLoopLvl, 70}});
    prog("LOOP Half Cloud", {{kMaster, -7.9f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 9}, {kSpread, 75}, {kCutoff, 2600},
                          {kAttack, 2500}, {kRelease, 9000}, {kRevMode, 1}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 65},
                          {kEvoDepth, 15}, {kLoopBars, 2}, {kLoopSpeed, 50}, {kLoopLvl, 60}, {kLoopGrain, 40}});
    prog("LOOP Reverse Tide", {{kMaster, -9.2f}, {kOsc1Wave, 2}, {kOsc1Morph, 25}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 45}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 1900},
                          {kAttack, 3000}, {kRelease, 10000}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70},
                          {kEvoDepth, 15}, {kLoopBars, 3}, {kLoopRev, 1}, {kLoopLvl, 65}});

    // ---- 1.41: binaural space (for headphones). Level-matched to Init Nebula (tests/bintest.cpp).
    prog("MOV Binaural Orbit", {{kMaster, -4.1f}, {kOsc1Wave, 1}, {kOsc1Morph, 35}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 9}, {kSpread, 60}, {kCutoff, 2400},
                          {kAttack, 3000}, {kRelease, 11000}, {kRevMode, 1}, {kRevSize, 85}, {kRevMix, 40},
                          {kBloom, 65}, {kEvoDepth, 15}, {kGravity, 80}, {kGravRate, 25}, {kBinOn, 1}, {kBinDepth, 80}});
    prog("MOV Headphone Flyby", {{kMaster, -8.5f}, {kOsc1Wave, 2}, {kOsc1Morph, 25}, {kOsc2Wave, 1}, {kOsc2Fine, 6},
                          {kOsc2Level, 40}, {kUnison, 4}, {kDetune, 10}, {kSpread, 70}, {kCutoff, 2000},
                          {kAttack, 2500}, {kRelease, 10000}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 65},
                          {kEvoDepth, 10}, {kGravity, 40}, {kFlySpeed, 35}, {kFlyDist, 30}, {kFlyDir, 2},
                          {kFlySrc, 2}, {kBinOn, 1}, {kBinDepth, 90}});

    // ---- 1.42: diatonic progressions (Prog Mode Diatonic: the chord quality follows the degree).
    // Play the Root (C for the first, A for the second): the chord tones stay inside the scale.
    prog("PRG Diatonic Keys", {{kMaster, -8.0f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 8}, {kSpread, 75}, {kCutoff, 2600},
                          {kAttack, 2000}, {kRelease, 9000}, {kDroneVox, 10}, {kChordLvl, 45}, {kRevMode, 1},
                          {kRevSize, 85}, {kRevMix, 45}, {kBloom, 60}, {kEvoDepth, 10},
                          {kProgPat, 3}, {kProgBars, 1}, {kProgGlide, 1800}, {kProgMode, 1}});
    prog("PRG Diatonic Minor", {{kMaster, -9.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Fine, 6},
                          {kOsc2Level, 40}, {kUnison, 3}, {kDetune, 9}, {kSpread, 75}, {kCutoff, 1900},
                          {kAttack, 3000}, {kRelease, 11000}, {kScale, 1}, {kRoot, 9}, {kDroneVox, 8},
                          {kChordLvl, 40}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70}, {kShimmer, 20},
                          {kEvoDepth, 15}, {kProgPat, 5}, {kProgBars, 2}, {kProgGlide, 3500}, {kProgMode, 1}});
    prog("PRG Diatonic Circle", {{kMaster, -8.0f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 6}, {kSpread, 70}, {kCutoff, 3200},
                          {kAttack, 1500}, {kRelease, 8000}, {kDroneVox, 11}, {kChordLvl, 40}, {kHarmDrift, 25},
                          {kRevMode, 1}, {kRevSize, 85}, {kRevMix, 50}, {kShimmer, 20},
                          {kEvoDepth, 10}, {kProgPat, 7}, {kProgBars, 1}, {kProgGlide, 1200}, {kProgMode, 1}});

    // ---- 1.54: the BHL family (Black Hole). Every program plays the Black Hole (HORIZON page) at
    // its own Horizon and rests in tune: Redshift 0 (the hole only darkens and slows the sound), or
    // a Horizon / Redshift pair whose redshift is a whole interval (Redshift -12 x smoothstep(h):
    // h 44.42 % = a fourth down, 55.57 % = a fifth down, 100 % = an octave down). Macro 1 always
    // moves Horizon (in or out); COLLAPSE falls in over the program's Fall Time.
    auto mac = [](int m, int r) { return kMac1DstA + 6 * m + 2 * r; };
    prog("BHL Init", {{kMaster, -6.5f}, {kHorizon, 50}, {kRedshift, 0},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 50},
                          {mac(1, 0), Move::kCutoff}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kReso}, {mac(1, 1) + 1, 20},
                          {mac(2, 0), Move::kWidth}, {mac(2, 0) + 1, 60}, {mac(2, 1), Move::kDetune}, {mac(2, 1) + 1, 40},
                          {mac(3, 0), Move::kRevSend}, {mac(3, 0) + 1, 60}, {mac(3, 1), Move::kShimmer}, {mac(3, 1) + 1, 40}});
    // Slow Fall: a dark minor pad that rests a fifth down; Macro 1 / COLLAPSE (60 s) let it sink
    // to the octave while its sway, echoes and evolution slow to a stop.
    prog("BHL Slow Fall", {{kMaster, -8.0f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kSubLevel, 30}, {kUnison, 4}, {kDetune, 12}, {kSpread, 80},
                          {kCutoff, 1500}, {kReso, 25}, {kLfoRate, 0.08f}, {kLfoDepth, 40},
                          {kAttack, 4000}, {kRelease, 14000}, {kDroneVox, 3}, {kChordLvl, 40}, {kRoot, 2}, {kScale, 1},
                          {kStability, 90}, {kDlyDiv, 13}, {kDlyFb, 40}, {kDlyMix, 12},
                          {kRevSize, 92}, {kRevMix, 55}, {kBloom, 75}, {kEvoSpeed, 25}, {kEvoDepth, 45},
                          {kMovement, 50}, {kGravity, 40}, {kVoices, 6},
                          {kHorizon, 55.57f}, {kRedshift, -12}, {kFallTime, 60},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 44.43f},
                          {mac(1, 0), Move::kCutoff}, {mac(1, 0) + 1, 40}, {mac(1, 1), Move::kRevSend}, {mac(1, 1) + 1, 30},
                          {mac(2, 0), Move::kDetune}, {mac(2, 0) + 1, 40}, {mac(2, 1), Move::kWidth}, {mac(2, 1) + 1, 50},
                          {mac(3, 0), Move::kDlyFb}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kRevSend}, {mac(3, 1) + 1, 20}});
    // Accretion Disk: a grain-dusted choir with the noise disk orbiting your head.
    prog("BHL Accretion Disk", {{kMaster, -7.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 40}, {kUnison, 4}, {kDetune, 10}, {kSpread, 85}, {kCutoff, 2400},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 4}, {kChordLvl, 45}, {kRoot, 9}, {kScale, 2},
                          {kStability, 90}, {kRevSize, 90}, {kRevMix, 50}, {kBloom, 70}, {kShimmer, 15},
                          {kEvoDepth, 30}, {kMovement, 60}, {kGravity, 50}, {kVoices, 6},
                          {kGrainMix, 35}, {kGrainSize, 120}, {kGrainDens, 16}, {kGrainSpray, 50}, {kGrainSprd, 80},
                          {kHorizon, 60}, {kRedshift, 0}, {kFallTime, 25},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 40},
                          {mac(1, 0), Move::kGrainDens}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kGrainSpray}, {mac(1, 1) + 1, 40},
                          {mac(2, 0), Move::kWidth}, {mac(2, 0) + 1, 60}, {mac(2, 1), Move::kDetune}, {mac(2, 1) + 1, 30},
                          {mac(3, 0), Move::kShimmer}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kRevSend}, {mac(3, 1) + 1, 30}});
    // Hawking Sparks: a glassy Lydian drone near the horizon; bright sparks fly out of the dark.
    prog("BHL Hawking Sparks", {{kMaster, -10.7f}, {kOsc1Wave, 0}, {kOsc1Morph, 70}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Semi, 7}, {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 6}, {kSpread, 85},
                          {kCutoff, 3500}, {kAir, 40}, {kAttack, 2500}, {kRelease, 12000}, {kDroneVox, 1},
                          {kChordLvl, 35}, {kRoot, 4}, {kScale, 4}, {kTuning, 1}, {kStability, 100},
                          {kDlyDiv, 13}, {kDlyFb, 45}, {kDlyMix, 18}, {kRevMode, 1}, {kRevSize, 95}, {kRevMix, 58},
                          {kBloom, 85}, {kShimmer, 25}, {kEvoDepth, 20}, {kDream, 35}, {kVoices, 6},
                          {kHorizon, 75}, {kRedshift, 0}, {kFallTime, 15}, {kSparks, 100},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 25},
                          {mac(1, 0), Move::kShimmer}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kRevSend}, {mac(1, 1) + 1, 25},
                          {mac(2, 0), Move::kDlyFb}, {mac(2, 0) + 1, 60}, {mac(2, 1), Move::kWidth}, {mac(2, 1) + 1, 40},
                          {mac(3, 0), Move::kCutoff}, {mac(3, 0) + 1, -40}, {mac(3, 1), Move::kDetune}, {mac(3, 1) + 1, 30}});
    // White Hole: a bright shimmer choir outside the hole (Horizon 0). COLLAPSE falls an octave in
    // 8 s; the second press bounces it back out in a burst of sparks.
    prog("BHL White Hole", {{kMaster, -10.5f}, {kOsc1Wave, 1}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 40}, {kUnison, 4}, {kDetune, 12}, {kSpread, 90}, {kCutoff, 3000}, {kReso, 20},
                          {kEnsMix, 50}, {kEnsDepth, 50}, {kAttack, 2500}, {kRelease, 12000},
                          {kDroneVox, 4}, {kVoicing, 2}, {kChordLvl, 50}, {kRoot, 7}, {kScale, 4},
                          {kStability, 95}, {kRevMode, 1}, {kShimInt, 1}, {kRevSize, 95}, {kRevMix, 55},
                          {kBloom, 80}, {kShimmer, 45}, {kEvoDepth, 30}, {kDream, 50}, {kVoices, 6},
                          {kHorizon, 0}, {kRedshift, -12}, {kFallTime, 8},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 100},
                          {mac(1, 0), Move::kShimmer}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kRevSend}, {mac(1, 1) + 1, 30},
                          {mac(2, 0), Move::kWidth}, {mac(2, 0) + 1, 60}, {mac(2, 1), Move::kDetune}, {mac(2, 1) + 1, 40},
                          {mac(3, 0), Move::kCutoff}, {mac(3, 0) + 1, -50}, {mac(3, 1), Move::kReso}, {mac(3, 1) + 1, 25}});
    // Spaghetti: a wide detuned saw stack that rests a fourth down; towards the horizon the unison
    // stretches further and further apart.
    prog("BHL Spaghetti", {{kMaster, -11.2f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 2}, {kOsc2Fine, -9},
                          {kOsc2Level, 50}, {kUnison, 5}, {kDetune, 18}, {kSpread, 70}, {kCutoff, 1800}, {kReso, 30},
                          {kDrive, 25}, {kEnsMix, 40}, {kEnsDepth, 60}, {kAttack, 3000}, {kRelease, 12000},
                          {kDroneVox, 2}, {kChordLvl, 40}, {kHarmDrift, 20}, {kStability, 70},
                          {kRevSize, 85}, {kRevMix, 48}, {kBloom, 65}, {kEvoDepth, 40}, {kMovement, 55}, {kVoices, 6},
                          {kHorizon, 44.42f}, {kRedshift, -12}, {kFallTime, 20},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 55.58f},
                          {mac(1, 0), Move::kDetune}, {mac(1, 0) + 1, 60}, {mac(1, 1), Move::kWidth}, {mac(1, 1) + 1, 50},
                          {mac(2, 0), Move::kCutoff}, {mac(2, 0) + 1, 50}, {mac(2, 1), Move::kReso}, {mac(2, 1) + 1, 25},
                          {mac(3, 0), Move::kRevSend}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kShimmer}, {mac(3, 1) + 1, 30}});
    // Event Horizon: a deep subharmonic drone hovering just outside the horizon (86 %); Macro 1
    // tips it over the edge, where the reverb freezes and the sound is trapped.
    prog("BHL Event Horizon", {{kMaster, -9.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 60}, {kOsc2Wave, 3}, {kOsc2Morph, 30},
                          {kOsc2Oct, -1}, {kOsc2Fine, -6}, {kOsc2Level, 50}, {kSubLevel, 40}, {kUnison, 3}, {kDetune, 10},
                          {kCutoff, 1200}, {kReso, 35}, {kLfoRate, 0.05f}, {kLfoDepth, 35}, {kDrive, 30},
                          {kAttack, 5000}, {kRelease, 15000}, {kDroneVox, 1}, {kChordLvl, 45}, {kRoot, 5}, {kScale, 3},
                          {kStability, 85}, {kRevSize, 95}, {kRevDamp, 55}, {kRevMix, 55}, {kBloom, 75},
                          {kEvoDepth, 40}, {kMemory, 25}, {kVoices, 6}, {kSubh1Lvl, 40},
                          {kHorizon, 86}, {kRedshift, 0}, {kFallTime, 30},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 14},
                          {mac(1, 0), Move::kCutoff}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kReso}, {mac(1, 1) + 1, 20},
                          {mac(2, 0), Move::kDetune}, {mac(2, 0) + 1, 40}, {mac(2, 1), Move::kWidth}, {mac(2, 1) + 1, 50},
                          {mac(3, 0), Move::kRevSend}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kDlyFb}, {mac(3, 1) + 1, 40}});
    // Singularity: inside the hole (Horizon 100): an octave down, time stopped, the reverb frozen,
    // sympathetic strings ringing in the dark. Macro 1 pulls it back out (Horizon -100).
    prog("BHL Singularity", {{kMaster, -0.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kSubLevel, 25}, {kUnison, 3}, {kDetune, 8}, {kSpread, 80},
                          {kCutoff, 2200}, {kAttack, 4000}, {kRelease, 16000}, {kDroneVox, 3}, {kChordLvl, 40},
                          {kRoot, 0}, {kScale, 1}, {kStability, 100}, {kRevSize, 95}, {kRevMix, 55}, {kBloom, 80},
                          {kShimmer, 20}, {kEvoDepth, 25}, {kDream, 30}, {kVoices, 6},
                          {kStrMix, 35}, {kStrDecay, 12}, {kStrBright, 45},
                          {kHorizon, 100}, {kRedshift, -12}, {kFallTime, 40},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, -100},
                          {mac(1, 0), Move::kStrMix}, {mac(1, 0) + 1, 60}, {mac(1, 1), Move::kStrBright}, {mac(1, 1) + 1, 40},
                          {mac(2, 0), Move::kWidth}, {mac(2, 0) + 1, 60}, {mac(2, 1), Move::kDetune}, {mac(2, 1) + 1, 40},
                          {mac(3, 0), Move::kCutoff}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kShimmer}, {mac(3, 1) + 1, 40}});

    // ---- 1.62: the CSM family (Cosmos). Every program plays the Cosmos stage (LAYERS > COSMOS) over its
    // own drone; Macro 1 always opens the space (Rev Send, Width). Appended after BHL: numbers 156-161.
    prog("CSM Init", {{kMaster, -6.1f}, {kCosmosOn, 1}});
    // Whistler Night: a dark D Phrygian pad; whistlers fall onto its notes, a faint tuned hiss under them.
    prog("CSM Whistler Night", {{kMaster, -9.3f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Fine, 7},
                          {kOsc2Level, 35}, {kSubLevel, 25}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80},
                          {kCutoff, 1600}, {kReso, 20}, {kAttack, 4000}, {kRelease, 14000}, {kDroneVox, 3},
                          {kChordLvl, 40}, {kRoot, 2}, {kScale, 3}, {kStability, 90},
                          {kRevSize, 92}, {kRevMix, 50}, {kBloom, 70}, {kEvoDepth, 30}, {kVoices, 6},
                          {kCosmosOn, 1}, {kCosLvl, 80}, {kWhistlers, 65}, {kWhisFall, 3.0f}, {kMagChorus, 0},
                          {kCosHiss, 30}, {kCosKey, 90},
                          {mac(0, 0), Move::kRevSend}, {mac(0, 0) + 1, 40}, {mac(0, 1), Move::kWidth}, {mac(0, 1) + 1, 40},
                          {mac(1, 0), Move::kCutoff}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kReso}, {mac(1, 1) + 1, 20},
                          {mac(2, 0), Move::kDetune}, {mac(2, 0) + 1, 40}, {mac(2, 1), Move::kLayer}, {mac(2, 1) + 1, 40},
                          {mac(3, 0), Move::kShimmer}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kDlyFb}, {mac(3, 1) + 1, 30}});
    // Dawn Chorus: a bright Lydian shimmer; the magnetosphere's rising chirps in slow storms.
    prog("CSM Dawn Chorus", {{kMaster, -11.1f}, {kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 30}, {kUnison, 3}, {kDetune, 8}, {kSpread, 85}, {kCutoff, 3200}, {kAir, 30},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 1}, {kChordLvl, 35}, {kRoot, 7}, {kScale, 4},
                          {kStability, 95}, {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 52}, {kBloom, 75}, {kShimmer, 25},
                          {kEvoDepth, 20}, {kDream, 30}, {kVoices, 6},
                          {kCosmosOn, 1}, {kCosLvl, 75}, {kWhistlers, 20}, {kMagChorus, 70}, {kChorusRise, 65},
                          {kCosHiss, 15}, {kCosKey, 100}, {kCosTone, 60},
                          {mac(0, 0), Move::kRevSend}, {mac(0, 0) + 1, 40}, {mac(0, 1), Move::kWidth}, {mac(0, 1) + 1, 40},
                          {mac(1, 0), Move::kShimmer}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kRevSend}, {mac(1, 1) + 1, 20},
                          {mac(2, 0), Move::kCutoff}, {mac(2, 0) + 1, -40}, {mac(2, 1), Move::kDetune}, {mac(2, 1) + 1, 30},
                          {mac(3, 0), Move::kDlyFb}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kWidth}, {mac(3, 1) + 1, 30}});
    // Pulsar Clock: a deep minor drone keeping time with a pulsar on a Euclidean 5 of 16 (the MPC tempo).
    prog("CSM Pulsar Clock", {{kMaster, -10.1f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                          {kOsc2Level, 40}, {kSubLevel, 30}, {kUnison, 3}, {kDetune, 10}, {kSpread, 75},
                          {kCutoff, 1400}, {kReso, 25}, {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 3},
                          {kChordLvl, 40}, {kRoot, 9}, {kScale, 1}, {kStability, 90}, {kDlyDiv, 13}, {kDlyFb, 35},
                          {kDlyMix, 15}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 60}, {kEvoDepth, 25}, {kVoices, 6},
                          {kCosmosOn, 1}, {kCosLvl, 75}, {kWhistlers, 15}, {kMagChorus, 0}, {kPulsar, 70},
                          {kEucPulsar, 5}, {kPulsarTone, 35}, {kCosHiss, 20}, {kCosKey, 90},
                          {mac(0, 0), Move::kRevSend}, {mac(0, 0) + 1, 40}, {mac(0, 1), Move::kWidth}, {mac(0, 1) + 1, 40},
                          {mac(1, 0), Move::kCutoff}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kReso}, {mac(1, 1) + 1, 20},
                          {mac(2, 0), Move::kDlyFb}, {mac(2, 0) + 1, 50}, {mac(2, 1), Move::kDetune}, {mac(2, 1) + 1, 30},
                          {mac(3, 0), Move::kShimmer}, {mac(3, 0) + 1, 40}, {mac(3, 1), Move::kRevSend}, {mac(3, 1) + 1, 20}});
    // Deep Field: a wide still chord in the background hiss of the sky, tuned to the key.
    prog("CSM Deep Field", {{kMaster, -11.7f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 2}, {kOsc2Fine, 6},
                          {kOsc2Level, 30}, {kUnison, 5}, {kDetune, 12}, {kSpread, 90}, {kCutoff, 2200},
                          {kAttack, 5000}, {kRelease, 16000}, {kDroneVox, 4}, {kVoicing, 2}, {kChordLvl, 45},
                          {kRoot, 4}, {kScale, 2}, {kStability, 100}, {kRevSize, 95}, {kRevMix, 55}, {kBloom, 80},
                          {kEvoDepth, 20}, {kDream, 40}, {kVoices, 6},
                          {kCosmosOn, 1}, {kCosLvl, 70}, {kWhistlers, 10}, {kMagChorus, 10}, {kCosHiss, 70},
                          {kCosKey, 100}, {kCosWidth, 100}, {kCosTone, 40},
                          {mac(0, 0), Move::kRevSend}, {mac(0, 0) + 1, 40}, {mac(0, 1), Move::kWidth}, {mac(0, 1) + 1, 40},
                          {mac(1, 0), Move::kCutoff}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kShimmer}, {mac(1, 1) + 1, 30},
                          {mac(2, 0), Move::kDetune}, {mac(2, 0) + 1, 40}, {mac(2, 1), Move::kLayer}, {mac(2, 1) + 1, 30},
                          {mac(3, 0), Move::kShimmer}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kDlyFb}, {mac(3, 1) + 1, 30}});
    // Shortwave Ghosts: a worn tape choir between stations: static, a heterodyne whistle, distant whistlers.
    prog("CSM Shortwave Ghosts", {{kMaster, -9.8f}, {kOsc1Wave, 1}, {kOsc1Morph, 35}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 14}, {kSpread, 70}, {kCutoff, 1800}, {kReso, 20},
                          {kDrive, 25}, {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 2}, {kChordLvl, 40},
                          {kRoot, 0}, {kScale, 1}, {kStability, 85}, {kMemory, 40}, {kRevSize, 85}, {kRevMix, 45},
                          {kBloom, 60}, {kEvoDepth, 35}, {kVoices, 6},
                          {kCosmosOn, 1}, {kCosLvl, 70}, {kWhistlers, 30}, {kMagChorus, 15}, {kCosHiss, 25},
                          {kCosStatic, 60}, {kCosKey, 80}, {kCosTone, 35},
                          {mac(0, 0), Move::kRevSend}, {mac(0, 0) + 1, 40}, {mac(0, 1), Move::kWidth}, {mac(0, 1) + 1, 40},
                          {mac(1, 0), Move::kCutoff}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kReso}, {mac(1, 1) + 1, 20},
                          {mac(2, 0), Move::kDetune}, {mac(2, 0) + 1, 40}, {mac(2, 1), Move::kWidth}, {mac(2, 1) + 1, 30},
                          {mac(3, 0), Move::kDlyFb}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kShimmer}, {mac(3, 1) + 1, 30}});

    // ---- 1.63: the TOUR family. Each program is a guided tour of one part of the instrument: it plays with
    // that part already on (the page to open is in the name), its XY pad (LIVE) plays that part (prog():
    // XY per family, TOUR = the program's own stage) and the macros are the standard set. Levels as the
    // other families (loudtest: -19.8 LUFS).
    // Gate & Duck: a warm chord chopped by the 16-step gate (RHYTHM / STEPS), breathing on the quarter notes.
    prog("TOUR Gate and Duck", {{kMaster, 0.1f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc2Wave, 1}, {kOsc2Fine, 7},
                          {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 10}, {kSpread, 75}, {kCutoff, 2400}, {kReso, 15},
                          {kAttack, 1500}, {kRelease, 8000}, {kDroneVox, 3}, {kChordLvl, 40}, {kRoot, 9}, {kScale, 1},
                          {kStability, 90}, {kRevSize, 80}, {kRevMix, 38}, {kBloom, 50}, {kEvoDepth, 20}, {kVoices, 6},
                          {kStepGate, 75}, {kSwing, 56}, {kStepChance, 92}, {kHuman, 20}, {kDuck, 35}});
    // Euclid Sky: stars and tuned water drops on two Euclidean patterns of the MPC tempo (RHYTHM: Euclid).
    prog("TOUR Euclid Sky", {{kMaster, -9.9f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 8}, {kSpread, 80}, {kCutoff, 2000},
                          {kAttack, 3000}, {kRelease, 10000}, {kDroneVox, 1}, {kChordLvl, 35}, {kRoot, 2}, {kScale, 4},
                          {kStability, 95}, {kRevSize, 88}, {kRevMix, 45}, {kBloom, 60}, {kEvoDepth, 20}, {kVoices, 6},
                          {kStarOn, 1}, {kStarLvl, 55}, {kStarDens, 60}, {kStarLen, 4.0f},
                          {kWaterOn, 1}, {kWaterLvl, 70}, {kWaterScene, 0}, {kDropSrc, 0}, {kDropDens, 40}, {kDropNotes, 1},
                          {kEucStars, 5}, {kEucDrops, 3}, {kEucRotate, 2}});
    // Cosmos Radio: every Cosmos layer a little: whistlers, the dawn chorus, a pulsar on 7 of 16, static.
    prog("TOUR Cosmos Radio", {{kMaster, -7.5f}, {kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Fine, 6},
                          {kOsc2Level, 30}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 1800}, {kReso, 15},
                          {kAttack, 4000}, {kRelease, 12000}, {kDroneVox, 3}, {kChordLvl, 40}, {kRoot, 5}, {kScale, 1},
                          {kStability, 90}, {kRevSize, 90}, {kRevMix, 48}, {kBloom, 65}, {kEvoDepth, 25}, {kVoices, 6},
                          {kCosmosOn, 1}, {kCosLvl, 75}, {kWhistlers, 35}, {kMagChorus, 30}, {kPulsar, 55},
                          {kEucPulsar, 7}, {kPulsarTone, 45}, {kCosHiss, 20}, {kCosStatic, 25}, {kCosKey, 85}});
    // Arp Steps: the chord strummed as a slow arpeggio (ARP): converging order, ratchets, accents.
    prog("TOUR Arp Steps", {{kMaster, -5.3f}, {kOsc1Wave, 0}, {kOsc1Morph, 55}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 2}, {kDetune, 6}, {kSpread, 70}, {kCutoff, 3000},
                          {kAttack, 800}, {kRelease, 9000}, {kDroneVox, 4}, {kChordLvl, 45}, {kRoot, 0}, {kScale, 4},
                          {kStability, 95}, {kDlyDiv, 13}, {kDlyFb, 35}, {kDlyMix, 15}, {kRevSize, 82}, {kRevMix, 42},
                          {kBloom, 50}, {kEvoDepth, 15}, {kVoices, 6},
                          {kStrumAmt, 70}, {kArpPat, 1}, {kRatchet, 30}, {kArpChance, 85}, {kAccent, 50}});
    // Black Hole: the drone near the horizon (HORIZON): Macro 1 / XY X pull it in, sparks on 5 of 16.
    prog("TOUR Black Hole", {{kMaster, -8.6f}, {kOsc1Wave, 1}, {kOsc1Morph, 45}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                          {kOsc2Level, 35}, {kSubLevel, 25}, {kUnison, 3}, {kDetune, 8}, {kSpread, 80}, {kCutoff, 2200},
                          {kAttack, 3000}, {kRelease, 12000}, {kDroneVox, 3}, {kChordLvl, 40}, {kRoot, 4}, {kScale, 3},
                          {kStability, 95}, {kRevMode, 1}, {kRevSize, 92}, {kRevMix, 52}, {kBloom, 75}, {kEvoDepth, 20},
                          {kVoices, 6}, {kHorizon, 45}, {kFallTime, 15}, {kSparks, 70}, {kEucSparks, 5},
                          {mac(0, 0), Move::kHorizon}, {mac(0, 0) + 1, 30},
                          {mac(1, 0), Move::kShimmer}, {mac(1, 0) + 1, 50}, {mac(1, 1), Move::kRevSend}, {mac(1, 1) + 1, 25},
                          {mac(2, 0), Move::kCutoff}, {mac(2, 0) + 1, 40}, {mac(2, 1), Move::kDetune}, {mac(2, 1) + 1, 30},
                          {mac(3, 0), Move::kDlyFb}, {mac(3, 0) + 1, 50}, {mac(3, 1), Move::kWidth}, {mac(3, 1) + 1, 30}});
    // Step Cloud: a grain cloud whose brightness follows the 16 step levels (STEPS > mod source Steps).
    prog("TOUR Step Cloud", {{kMaster, -7.9f}, {kOsc1Wave, 1}, {kOsc1Morph, 60}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                          {kOsc2Level, 25}, {kUnison, 3}, {kDetune, 10}, {kSpread, 80}, {kCutoff, 1800}, {kReso, 20},
                          {kAttack, 2500}, {kRelease, 10000}, {kDroneVox, 1}, {kChordLvl, 35}, {kRoot, 7}, {kScale, 0},
                          {kStability, 90}, {kRevSize, 85}, {kRevMix, 45}, {kBloom, 60}, {kEvoDepth, 20}, {kVoices, 6},
                          {kGrainMix, 45}, {kGrainDens, 14}, {kGrainSpray, 35},
                          {kM1Src, Move::kSrcSteps}, {kM1Src + 1, Move::kCutoff}, {kM1Src + 2, 35}, {kSeqGlide, 40}});

    // ---- 1.68: the DST family: big warm brass in the film-score manner of the early 80s. Every program plays the
    // 1.65 brass voice (Sub Shape Parabola, LP24 Warm, the filter envelope with Bite, Vel Bright, Key Track, a delayed
    // Vox LFO vibrato) and the 1.66 effects (Ping-Pong with Dly Sat, Ens Vintage, Rev Vast). 1.71: the family is the
    // instrument alone: no WATER rain and no CITY any more (they stay one turn away), five programs that only
    // differed by their surroundings became sounds of their own (Soft Horns, Frozen Glass, Midnight Reed, Ghost
    // Voices, Polar Bells) and three were added (Memory Strings, Final Flight, Cathedral Voices). Pressure plays
    // POWER. The macros are one gesture each: Macro 1 Swell (Amp Atk, FEnv Atk, Amp Rel longer), Macro 2 Space (Rev
    // Send, Width), Macro 3 Power (POWER + Tape Drive), Macro 4 Echo (Dly Feedback, a little more reverb); the XY pad:
    // X swell, Y space (prog(), DST). Numbers 168-182 (the 1.71 three after the twelve). Levels as the other
    // families (loudtest: -19.8 LUFS).
    {
        using PV = std::vector<std::pair<int, float>>;
        const PV base = {
            {kOsc1Wave, 2}, {kOsc1Morph, 0}, {kOsc2Wave, 2}, {kOsc2Fine, 7}, {kOsc2Level, 40},
            {kUnison, 4}, {kDetune, 14}, {kSpread, 85}, {kSubLevel, 35}, {kSubShape, 1}, {kNoiseLevel, 3},
            {kFltMode, 5}, {kCutoff, 1100}, {kReso, 15}, {kLfoDepth, 10},
            {kFenvAmt, 2.5f}, {kFenvAtk, 350}, {kFenvFall, 2500}, {kFenvSus, 35}, {kEnvBite, 40},
            {kVelBright, 40}, {kKeyTrack, 50}, {kAttack, 400}, {kRelease, 6000},
            {kVlfoRate, 5.0f}, {kVlfoDelay, 1.0f},
            {kM1Src, Move::kSrcVlfo}, {kM1Src + 1, Move::kPitch}, {kM1Src + 2, 3},
            {kEnsMode, 1}, {kEnsMix, 55}, {kEnsDepth, 60},
            {kDlyMode, 1}, {kDlySync, 1}, {kDlyDiv, 12}, {kDlyFb, 35}, {kDlySat, 35}, {kDlyMix, 16}, {kDlyTone, 3000},
            {kRevMode, 2}, {kRevSize, 85}, {kRevMix, 45}, {kRevDamp, 50}, {kBloom, 60}, {kShimmer, 0},
            {kDrive, 20}, {kStability, 90}, {kEvoDepth, 20}, {kVoices, 6},
            {kPrsDst1, Move::kPower}, {kPrsAmt1, 60},
            {mac(0, 0), Move::kAmpAtk}, {mac(0, 0) + 1, 60}, {mac(0, 1), Move::kFenvAtkD}, {mac(0, 1) + 1, 60},
            {mac(0, 2), Move::kAmpRel}, {mac(0, 2) + 1, 50},
            {mac(1, 0), Move::kRevSend}, {mac(1, 0) + 1, 45}, {mac(1, 1), Move::kWidth}, {mac(1, 1) + 1, 30},
            {mac(2, 0), Move::kPower}, {mac(2, 0) + 1, 70}, {mac(2, 1), Move::kDriveD}, {mac(2, 1) + 1, 40},
            {mac(3, 0), Move::kDlyFb}, {mac(3, 0) + 1, 60}, {mac(3, 1), Move::kRevSend}, {mac(3, 1) + 1, 20}};
        auto dst = [&](const char* name, const PV& own)
        {
            PV v = base;
            v.insert(v.end(), own.begin(), own.end());   // later pairs win
            prog(name, v);
        };
        // Colony Brass: the signature: two detuned saws through the warm 24 dB filter, the envelope blipping
        // open on every chord, ping-pong echoes and the vast hall.
        dst("DST Colony Brass", {{kMaster, -7.9f}, {kRoot, 2}, {kScale, 1}, {kDroneVox, 1}, {kChordLvl, 40}});
        // Neon Tower: a brighter, higher brass (square an octave up), a touch of shimmer.
        dst("DST Neon Tower", {{kMaster, -8.0f}, {kOsc2Wave, 3}, {kOsc2Oct, 1}, {kOsc2Fine, 4}, {kOsc2Level, 30},
                               {kCutoff, 1600}, {kFenvAmt, 2.0f}, {kEnvBite, 50}, {kRoot, 9}, {kScale, 2}, {kDroneVox, 3},
                               {kChordLvl, 35}, {kDlyDiv, 9}, {kShimmer, 15}, {kAir, 45}});
        // Pyramid Hall: a slow dark chord swelling into the largest hall.
        dst("DST Pyramid Hall", {{kMaster, -10.7f}, {kCutoff, 800}, {kFenvAmt, 2.0f}, {kFenvAtk, 1500}, {kFenvFall, 5000},
                                 {kFenvSus, 45}, {kEnvBite, 20}, {kAttack, 1800}, {kRelease, 12000}, {kRoot, 4}, {kScale, 3},
                                 {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 45}, {kRevSize, 100}, {kRevMix, 55}, {kBloom, 75},
                                 {kDlyMix, 10}});
        // Last Sunrise: a warm major brass, slow to open, a little worn tape.
        dst("DST Last Sunrise", {{kMaster, -7.9f}, {kOsc2Wave, 1}, {kOsc2Oct, 1}, {kOsc2Level, 30}, {kCutoff, 1300},
                                 {kFenvAmt, 3.0f}, {kFenvAtk, 900}, {kFenvFall, 4000}, {kFenvSus, 50}, {kEnvBite, 25},
                                 {kAttack, 1200}, {kRelease, 9000}, {kRoot, 7}, {kScale, 4}, {kDroneVox, 10}, {kChordLvl, 40},
                                 {kMemory, 20}, {kShimmer, 10}});
        // Skyline: the widest of them: a long ping-pong, the vintage ensemble at full width.
        dst("DST Skyline", {{kMaster, -7.9f}, {kUnison, 5}, {kDetune, 16}, {kSpread, 100}, {kCutoff, 1250},
                            {kRoot, 5}, {kScale, 2}, {kDroneVox, 3}, {kVoicing, 2}, {kChordLvl, 40}, {kEnsMix, 70},
                            {kEnsDepth, 75}, {kDlyFb, 45}, {kDlyMix, 22}});
        // Deep Sector: a low dark drone an octave down, the sub forward, driven.
        dst("DST Deep Sector", {{kMaster, -7.0f}, {kOsc1Oct, -1}, {kOsc2Oct, -1}, {kOsc2Fine, 9}, {kSubLevel, 50},
                                {kCutoff, 600}, {kReso, 20}, {kFenvAmt, 2.0f}, {kFenvFall, 3500}, {kFenvSus, 30}, {kEnvBite, 30},
                                {kAttack, 900}, {kRelease, 9000}, {kRoot, 0}, {kScale, 3}, {kDroneVox, 1}, {kChordLvl, 35},
                                {kRevSize, 95}, {kDrive, 30}});
        // Acid Sky: a resonant warm filter that bites hard, saturated echoes.
        dst("DST Acid Sky", {{kMaster, -8.4f}, {kOsc2Wave, 3}, {kOsc2Level, 35}, {kCutoff, 900}, {kReso, 55},
                             {kFenvAmt, 3.5f}, {kFenvAtk, 120}, {kFenvFall, 1200}, {kFenvSus, 25}, {kEnvBite, 70},
                             {kVelBright, 60}, {kRoot, 3}, {kScale, 1}, {kDroneVox, 1}, {kChordLvl, 30}, {kDlyDiv, 9},
                             {kDlySat, 60}, {kDlyFb, 45}, {kDrive, 35}});
        // Soft Horns (until 1.70 Rooftop Rain): a mellow horn section, triangle under the saw, a short soft blip,
        // close voicing; quick to speak, unlike the slow swells.
        dst("DST Soft Horns", {{kMaster, -6.7f}, {kOsc2Wave, 1}, {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 10},
                               {kCutoff, 700}, {kFenvAmt, 1.5f}, {kFenvAtk, 180}, {kFenvFall, 1500}, {kFenvSus, 40},
                               {kEnvBite, 15}, {kKeyTrack, 70}, {kAttack, 250}, {kRelease, 5000}, {kRoot, 10}, {kScale, 2},
                               {kDroneVox, 4}, {kChordLvl, 40}, {kRevSize, 75}, {kRevMix, 38}, {kDlyMix, 10}});
        // Frozen Glass (until 1.70 Frozen Rain): a glassy cold brass, a shimmer high in the hall.
        dst("DST Frozen Glass", {{kMaster, -7.4f}, {kOsc2Wave, 1}, {kOsc2Oct, 1}, {kOsc2Level, 35}, {kCutoff, 1700},
                                 {kFenvAmt, 1.5f}, {kFenvAtk, 500}, {kEnvBite, 20}, {kAttack, 1200}, {kRelease, 11000},
                                 {kRoot, 11}, {kScale, 5}, {kDroneVox, 2}, {kChordLvl, 40}, {kShimmer, 30}, {kRevDamp, 30},
                                 {kAir, 50}});
        // Midnight Reed (until 1.70 Night Flyby): one breathy, reedy voice per note (a square with a little saw and
        // breath noise), no chord tones, the vibrato coming in late and deep: a slow melody at night.
        dst("DST Midnight Reed", {{kMaster, -6.9f}, {kOsc1Wave, 3}, {kOsc1Morph, 30}, {kOsc2Wave, 2}, {kOsc2Level, 20},
                                  {kUnison, 2}, {kDetune, 6}, {kSpread, 50}, {kSubLevel, 15}, {kNoiseLevel, 10}, {kNoiseTone, 3500},
                                  {kCutoff, 950}, {kReso, 20}, {kFenvAmt, 2.0f}, {kFenvAtk, 200}, {kFenvFall, 1800}, {kFenvSus, 45},
                                  {kEnvBite, 25}, {kVelBright, 70}, {kAttack, 120}, {kRelease, 3500}, {kVlfoRate, 5.5f},
                                  {kVlfoDelay, 0.6f}, {kM1Src + 2, 6}, {kRoot, 5}, {kScale, 1}, {kDroneVox, 0}, {kChordLvl, 0},
                                  {kDlyDiv, 9}, {kDlyFb, 30}, {kDlyMix, 20}, {kEnsMix, 30}});
        // Ghost Voices (until 1.70 Neon Market): the brass turned into a soft choir: the formant filter on "oo"
        // drifting towards "ah", a slow bloom, the vintage ensemble.
        dst("DST Ghost Voices", {{kMaster, -11.7f}, {kOsc2Fine, 9}, {kOsc2Level, 50}, {kUnison, 5}, {kDetune, 16},
                                 {kCutoff, 2400}, {kFenvAmt, 1.0f}, {kFenvAtk, 1500}, {kEnvBite, 0}, {kAttack, 2500},
                                 {kRelease, 10000}, {kRoot, 7}, {kScale, 2}, {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 40},
                                 {kNoiseLevel, 8}, {kEnsMix, 70}, {kVowel, 80}, {kVowelMove, 35}, {kFmtMix, 75}, {kDlyMix, 10}});
        // Polar Bells (until 1.70 Refinery Flame): struck metal over the brass: self cross-FM sines, a fast blip
        // and a long ringing fall, shimmer in the vast hall.
        dst("DST Polar Bells", {{kMaster, -8.0f}, {kOsc1Wave, 0}, {kOsc2Wave, 0}, {kOsc2Oct, 1}, {kOsc2Semi, 7},
                                {kOsc2Fine, 0}, {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 5}, {kSubLevel, 0}, {kCutoff, 3500},
                                {kFenvAmt, 2.0f}, {kFenvAtk, 5}, {kFenvFall, 3000}, {kFenvSus, 20}, {kEnvBite, 50},
                                {kAttack, 10}, {kRelease, 9000}, {kXfmAmt, 55}, {kXfmMode, 2}, {kXfmTone, 75},
                                // Swell: slower and softer (less cross FM): the struck bell turns bowed.
                                {mac(0, 0) + 1, 100}, {mac(0, 1) + 1, 100}, {mac(0, 2), Move::kXfm}, {mac(0, 2) + 1, -40},
                                {kRoot, 1}, {kScale, 5}, {kDroneVox, 2}, {kChordLvl, 30}, {kShimmer, 25}, {kRevSize, 95},
                                {kRevMix, 50}, {kEnsMix, 35}});
        // ---- 1.71: three more in the same manner.
        // Memory Strings: the polysynth strings of the time: two saws, a gentle filter, the vintage ensemble deep
        // and wide, a slow bow.
        dst("DST Memory Strings", {{kMaster, -9.1f}, {kOsc2Fine, 12}, {kOsc2Level, 55}, {kUnison, 5}, {kDetune, 18},
                                   {kSubLevel, 15}, {kCutoff, 2200}, {kReso, 8}, {kFenvAmt, 0.8f}, {kFenvAtk, 1200},
                                   {kEnvBite, 0}, {kVelBright, 25}, {kAttack, 1600}, {kRelease, 9000}, {kRoot, 9},
                                   {kScale, 1}, {kDroneVox, 8}, {kVoicing, 1}, {kChordLvl, 40}, {kEnsMix, 85}, {kEnsDepth, 80},
                                   {kDlyMix, 8}});
        // Final Flight: the brass fanfare: fast and bright, the envelope snapping wide open, resonance and a bold
        // bite, eighth-note ping-pong.
        dst("DST Final Flight", {{kMaster, -8.3f}, {kUnison, 5}, {kDetune, 15}, {kCutoff, 1400}, {kReso, 30},
                                 {kFenvAmt, 4.0f}, {kFenvAtk, 40}, {kFenvFall, 900}, {kFenvSus, 40}, {kEnvBite, 75},
                                 {kVelBright, 70}, {kAttack, 30}, {kRelease, 4000}, {kRoot, 2}, {kScale, 0}, {kDroneVox, 1},
                                 {kChordLvl, 40}, {kDlyDiv, 9}, {kDlyFb, 40}, {kDlyMix, 20}, {kDrive, 30},
                                 {mac(0, 0) + 1, 100}, {mac(0, 1) + 1, 100}});   // Swell: the fanfare turns into a slow swell
        // Cathedral Voices: a great choir in the vast hall: "ah" formants, an octave of voices, a slow bloom and a
        // little shimmer above.
        dst("DST Cathedral Voices", {{kMaster, -11.3f}, {kOsc2Oct, 1}, {kOsc2Fine, 5}, {kOsc2Level, 35}, {kUnison, 6},
                                     {kDetune, 18}, {kCutoff, 3000}, {kFenvAmt, 0.5f}, {kEnvBite, 0}, {kAttack, 3500},
                                     {kRelease, 12000}, {kNoiseLevel, 10}, {kRoot, 4}, {kScale, 1}, {kDroneVox, 3},
                                     {kVoicing, 2}, {kChordLvl, 45}, {kVowel, 20}, {kVowelMove, 20}, {kFmtMix, 85},
                                     {kRevSize, 100}, {kRevMix, 55}, {kBloom, 80}, {kShimmer, 20}, {kDlyMix, 6}});
    }

    // ---- 1.70: the SKY family: programs that play the 1.64 extras, each one obvious within seconds. Endless (the
    // Shepard-Risset layer, EVOLVE), Satellite (the slow melodic line, STARS) and the Tide mod source (MOD 1-8, Src
    // Tide; Tide Bars on the MPC tempo or Tide Time in minutes). A calm pad under each, so the feature leads. The
    // macros are the standard set (Endless / Satellite are levels, not mod destinations); XY: brightness and space.
    // Appended after DST (numbers 180-187; 183-190 since 1.71). Levels as the other families (loudtest: -19.8 LUFS).
    {
        using PV = std::vector<std::pair<int, float>>;
        const PV pad = {
            {kOsc1Wave, 1}, {kOsc1Morph, 45}, {kOsc2Wave, 2}, {kOsc2Fine, 6}, {kOsc2Level, 25},
            {kUnison, 3}, {kDetune, 9}, {kSpread, 80}, {kCutoff, 1600}, {kReso, 10},
            {kAttack, 3000}, {kRelease, 10000}, {kChordLvl, 35}, {kStability, 95},
            {kRevSize, 88}, {kRevMix, 45}, {kBloom, 60}, {kEvoDepth, 15}, {kVoices, 6}};
        auto sky = [&](const char* name, const PV& own)
        {
            PV v = pad;
            v.insert(v.end(), own.begin(), own.end());   // later pairs win
            prog(name, v);
        };
        // Endless Rise: a choir of octaves climbing forever over a quiet fifth, a gentle glissando.
        sky("SKY Endless Rise", {{kMaster, -2.1f}, {kRoot, 2}, {kScale, 4}, {kDroneVox, 1},
                                 {kOsc1Level, 30}, {kOsc2Level, 12}, {kChordLvl, 20}, {kEndless, 100}, {kEndDir, 0}, {kEndTime, 24}, {kEndMode, 0}});
        // Endless Fall: the same choir sinking forever, darker, in the minor key.
        sky("SKY Endless Fall", {{kMaster, -1.1f}, {kCutoff, 1100}, {kRoot, 9}, {kScale, 1}, {kDroneVox, 7},
                                 {kOsc1Level, 30}, {kOsc2Level, 12}, {kChordLvl, 20}, {kEndless, 100}, {kEndDir, 1}, {kEndTime, 30}, {kEndMode, 0}, {kRevMode, 2}});
        // Shepard Stairs: the endless rise in steps of the scale, faster: a staircase that never ends.
        sky("SKY Shepard Stairs", {{kMaster, -1.9f}, {kRoot, 0}, {kScale, 2}, {kDroneVox, 2},
                                   {kOsc1Level, 30}, {kOsc2Level, 12}, {kChordLvl, 20}, {kEndless, 100}, {kEndDir, 0}, {kEndTime, 10}, {kEndMode, 1},
                                   {kDlyDiv, 12}, {kDlyFb, 30}, {kDlyMix, 12}});
        // Satellite: one soft voice wandering slowly over a still drone, in key.
        sky("SKY Satellite", {{kMaster, -6.8f}, {kRoot, 4}, {kScale, 5}, {kDroneVox, 4},
                              {kOsc1Level, 55}, {kSatellite, 95}, {kSatPace, 4.0f}, {kSatGlide, 35}, {kSatRange, 1}});
        // Night Orbit: a slower, gliding line over two octaves, faint stars around it.
        sky("SKY Night Orbit", {{kMaster, -5.8f}, {kCutoff, 1300}, {kRoot, 7}, {kScale, 2}, {kDroneVox, 3},
                                {kOsc1Level, 55}, {kSatellite, 95}, {kSatPace, 8.0f}, {kSatGlide, 70}, {kSatRange, 1},
                                {kStarOn, 1}, {kStarLvl, 30}, {kStarDens, 25}});
        // Tide Swell: one slow wave every 8 bars of the MPC tempo opens the filter and the space, then closes them.
        sky("SKY Tide Swell", {{kMaster, -6.5f}, {kCutoff, 1200}, {kRoot, 5}, {kScale, 1}, {kDroneVox, 3},
                               {kTideBars, 1},
                               {kM1Src, Move::kSrcTide}, {kM1Src + 1, Move::kCutoff}, {kM1Src + 2, 45},
                               {kM1Src + 3, Move::kSrcTide}, {kM1Src + 4, Move::kRevSend}, {kM1Src + 5, 30}});
        // Long Tide: a 3-minute tide for long pieces: brightness and width breathe so slowly you only notice the change.
        sky("SKY Long Tide", {{kMaster, -8.0f}, {kRoot, 11}, {kScale, 2}, {kDroneVox, 8}, {kTideTime, 3.0f},
                              {kM1Src, Move::kSrcTide}, {kM1Src + 1, Move::kCutoff}, {kM1Src + 2, 50},
                              {kM1Src + 3, Move::kSrcTide}, {kM1Src + 4, Move::kWidth}, {kM1Src + 5, 40}});
        // Ascension: everything at once: the endless rise, the satellite line above it, a 16-bar tide on the filter.
        sky("SKY Ascension", {{kMaster, -5.4f}, {kRoot, 2}, {kScale, 4}, {kDroneVox, 3},
                              {kOsc1Level, 50}, {kChordLvl, 25}, {kEndless, 85}, {kEndDir, 0}, {kEndTime, 30}, {kEndMode, 0},
                              {kSatellite, 80}, {kSatPace, 6.0f}, {kSatGlide, 50}, {kSatRange, 2},
                              {kTideBars, 2},
                              {kM1Src, Move::kSrcTide}, {kM1Src + 1, Move::kCutoff}, {kM1Src + 2, 40}});
    }

    // ---- 1.78: the NOR family: the night scenes of an early-80s noir science-fiction score, what DST (the brass
    // alone) leaves out: brass pads in the rain of a city at night (WATER Rain + CITY), long swelling pads that sink
    // in pitch as they fade, glassy chimes and far bells in the vast hall, a breathy synthetic sax, electric-grand
    // keys and slow dark pulsing bass drones. The same warm voice and effects as DST (Sub Parabola, LP24 Warm, the
    // filter envelope with Bite, Ens Vintage, Ping-Pong with Dly Sat, Rev Vast). Pressure plays POWER. The macros are
    // one gesture each: Macro 1 Swell (Amp Atk, FEnv Atk, Amp Rel longer, as DST), Macro 2 Space (Rev Send, Width),
    // Macro 3 Power (POWER + Tape Drive), Macro 4 Fall (Horizon: the Black Hole's redshift lowers every pitch and
    // darkens the sound; Redshift -12 st, no sparks); the XY pad: X swell, Y fall (prog(), NOR). The two sinking pads
    // reach the Black Hole by themselves: Follow -> Horizon -100 % over a Horizon of 55-65 %, so while the chord
    // sounds loud the horizon is 0 and as it fades the pitch falls. Appended after SKY (numbers 191-200). No new
    // parameter. Levels as the other families (loudtest: -19.8 LUFS; the struck sounds measured over their ring).
    {
        using PV = std::vector<std::pair<int, float>>;
        const PV base = {
            {kOsc1Wave, 2}, {kOsc1Morph, 0}, {kOsc2Wave, 2}, {kOsc2Fine, 7}, {kOsc2Level, 40},
            {kUnison, 4}, {kDetune, 14}, {kSpread, 85}, {kSubLevel, 35}, {kSubShape, 1}, {kNoiseLevel, 3},
            {kFltMode, 5}, {kCutoff, 1100}, {kReso, 15}, {kLfoDepth, 10},
            {kFenvAmt, 2.5f}, {kFenvAtk, 350}, {kFenvFall, 2500}, {kFenvSus, 35}, {kEnvBite, 40},
            {kVelBright, 40}, {kKeyTrack, 50}, {kAttack, 400}, {kRelease, 6000},
            {kVlfoRate, 5.0f}, {kVlfoDelay, 1.0f},
            {kM1Src, Move::kSrcVlfo}, {kM1Src + 1, Move::kPitch}, {kM1Src + 2, 3},
            {kEnsMode, 1}, {kEnsMix, 55}, {kEnsDepth, 60},
            {kDlyMode, 1}, {kDlySync, 1}, {kDlyDiv, 12}, {kDlyFb, 35}, {kDlySat, 35}, {kDlyMix, 14}, {kDlyTone, 3000},
            {kRevMode, 2}, {kRevSize, 88}, {kRevMix, 45}, {kRevDamp, 50}, {kBloom, 60}, {kShimmer, 0},
            {kDrive, 20}, {kStability, 90}, {kEvoDepth, 20}, {kVoices, 6},
            {kRedshift, -12.0f}, {kSparks, 0},
            {kPrsDst1, Move::kPower}, {kPrsAmt1, 60},
            {mac(0, 0), Move::kAmpAtk}, {mac(0, 0) + 1, 60}, {mac(0, 1), Move::kFenvAtkD}, {mac(0, 1) + 1, 60},
            {mac(0, 2), Move::kAmpRel}, {mac(0, 2) + 1, 50},
            {mac(1, 0), Move::kRevSend}, {mac(1, 0) + 1, 45}, {mac(1, 1), Move::kWidth}, {mac(1, 1) + 1, 30},
            {mac(2, 0), Move::kPower}, {mac(2, 0) + 1, 70}, {mac(2, 1), Move::kDriveD}, {mac(2, 1) + 1, 40},
            {mac(3, 0), Move::kHorizon}, {mac(3, 0) + 1, 60}};
        // The night around the brass: WATER Rain (the real rain) and CITY.
        const PV night = {{kWaterOn, 1}, {kWaterScene, 1}, {kWaterLvl, 30}, {kDropDens, 50},
                          {kCityOn, 1}, {kCityLvl, 40}, {kCityTone, 40}, {kEvtRate, 10}, {kEvtMix, 45},
                          {kCityDist, 70}, {kCityWidth, 85}};
        // The sinking pads: three Follow -> Horizon routes at -100 % over Horizon 80 % (h = 0.8 - 3 x Follow, Follow
        // Gain 0: Follow is 0 .. 1 from -40 to +8 dBFS on the synth bus, Follow Time 300 ms). A chord, or a single
        // soft note, holds the horizon at 0; a few seconds into the release the horizon opens and every pitch falls,
        // up to -11 st (Redshift -12 x smoothstep 0.8), darker. A swell rises out of the same fall. Macro 4 Fall needs two routes here (+100 / +60):
        // past half way the sounding pad sinks, at the top it falls to the horizon.
        // No vibrato on them (slot 1 cleared): with the XY pad's four slots that leaves one free for an EX example.
        const PV sink = {{kM1Src, 0}, {kM1Src + 1, 0}, {kM1Src + 2, 0},
                         {kM1Src + 3, Move::kSrcFollow}, {kM1Src + 4, Move::kHorizon}, {kM1Src + 5, -100},
                         {kM1Src + 6, Move::kSrcFollow}, {kM1Src + 7, Move::kHorizon}, {kM1Src + 8, -100},
                         {kM1Src + 9, Move::kSrcFollow}, {kM1Src + 10, Move::kHorizon}, {kM1Src + 11, -100},
                         {kFollowTime, 300.0f}, {kFollowGain, 0}, {kHorizon, 80}, {kVelBright, 0},
                         {mac(3, 0) + 1, 100}, {mac(3, 1), Move::kHorizon}, {mac(3, 1) + 1, 60}};
        auto nor = [&](const char* name, std::initializer_list<const PV*> parts)
        {
            PV v = base;
            for (const PV* p : parts) v.insert(v.end(), p->begin(), p->end());   // later pairs win
            prog(name, v);
        };
        // Wet Asphalt: the signature: a slow minor brass chord over a wet street, steady rain, traffic far below.
        const PV wet = {{kMaster, -8.9f}, {kCutoff, 1000}, {kFenvAmt, 2.0f}, {kFenvAtk, 800}, {kFenvFall, 4000},
                        {kFenvSus, 40}, {kEnvBite, 25}, {kAttack, 1500}, {kRelease, 10000}, {kRoot, 2}, {kScale, 1},
                        {kDroneVox, 1}, {kVoicing, 1}, {kChordLvl, 40}, {kWaterLvl, 35}, {kDropDens, 55}};
        nor("NOR Wet Asphalt", {&night, &wet});
        // Rooftop Vigil: soft horns and strings high above the city: the wind on the roof, a light rain, neon.
        const PV roof = {{kMaster, -8.5f}, {kOsc2Wave, 1}, {kOsc2Level, 45}, {kUnison, 5}, {kDetune, 16},
                         {kCutoff, 1500}, {kFenvAmt, 1.2f}, {kFenvAtk, 1200}, {kEnvBite, 10}, {kAttack, 2200},
                         {kRelease, 11000}, {kRoot, 9}, {kScale, 2}, {kDroneVox, 4}, {kVoicing, 2}, {kChordLvl, 40},
                         {kEnsMix, 75}, {kEnsDepth, 75}, {kWaterLvl, 18}, {kDropDens, 35}, {kCityScene, 6},
                         {kCityLvl, 45}, {kCityDist, 55}, {kEvtRate, 6}};
        nor("NOR Rooftop Vigil", {&night, &roof});
        // Slow Descent: a pad that swells for seconds, holds, and sinks as it fades. Quieter inside (oscillators at
        // about 55 %, Master up) so the horizon opens a few seconds into the release; a smaller, drier hall and a
        // straighter release keep the falling voices in front of the reverb.
        const PV descent = {{kMaster, -0.8f}, {kOsc1Level, 41}, {kOsc2Fine, 10}, {kOsc2Level, 27}, {kUnison, 5},
                            {kDetune, 16}, {kSubLevel, 19}, {kCutoff, 1400}, {kFenvAmt, 1.5f}, {kFenvAtk, 3000},
                            {kFenvFall, 6000}, {kFenvSus, 50}, {kEnvBite, 0}, {kAttack, 4000}, {kAtkCurve, 80},
                            {kRelease, 17000}, {kRelCurve, 30}, {kRoot, 9}, {kScale, 1}, {kDroneVox, 3}, {kVoicing, 1},
                            {kChordLvl, 22}, {kEnsMix, 70}, {kRevSize, 70}, {kRevMix, 25}, {kBloom, 20}, {kDlyMix, 8}};
        nor("NOR Slow Descent", {&descent, &sink});
        // Last Ember: darker: a low brass-and-strings chord in Phrygian that sinks as it dies away.
        const PV ember = {{kMaster, -0.3f}, {kOsc1Oct, -1}, {kOsc1Level, 44}, {kOsc2Fine, 9}, {kOsc2Level, 26},
                          {kSubLevel, 17}, {kCutoff, 900}, {kFenvAmt, 2.0f}, {kFenvAtk, 2500}, {kFenvFall, 6000},
                          {kFenvSus, 45}, {kEnvBite, 10}, {kAttack, 3500}, {kAtkCurve, 80}, {kRelease, 17000},
                          {kRelCurve, 30}, {kRoot, 4}, {kScale, 3}, {kDroneVox, 7}, {kVoicing, 1}, {kChordLvl, 23},
                          {kRevSize, 80}, {kRevMix, 25}, {kBloom, 25}, {kDlyMix, 6}};
        nor("NOR Last Ember", {&ember, &sink});
        // Glass Chimes: struck glass in the vast hall: a sine modulated by an inharmonic sine (Cross FM Self),
        // one-shot, ringing for seconds, the hall and a little shimmer around it. Only the notes you play.
        const PV chimes = {{kMaster, 2.3f}, {kOsc1Wave, 0}, {kOsc2Wave, 0}, {kOsc2Oct, 1}, {kOsc2Semi, 11},
                           {kOsc2Fine, 0}, {kOsc2Level, 12}, {kUnison, 2}, {kDetune, 4}, {kSpread, 70}, {kSubLevel, 0},
                           {kNoiseLevel, 0}, {kFltMode, 0}, {kCutoff, 6000}, {kReso, 0}, {kFenvAmt, 1.5f},
                           {kFenvAtk, 2}, {kFenvFall, 1500}, {kFenvSus, 0}, {kEnvBite, 60}, {kVelBright, 60},
                           {kKeyTrack, 80}, {kAttack, 3}, {kAmpDecay, 4500}, {kAmpSus, 0}, {kRelCurve, -30},
                           {kRelease, 6000}, {kXfmAmt, 45}, {kXfmMode, 2}, {kXfmTone, 85}, {kM1Src, 0}, {kM1Src + 1, 0}, {kM1Src + 2, 0},
                           {kDroneVox, 0}, {kChordLvl, 0}, {kRoot, 11}, {kScale, 5}, {kRevSize, 100}, {kRevMix, 55},
                           {kBloom, 70}, {kRevDamp, 30}, {kShimmer, 15}, {kEnsMix, 30}, {kDlyMix, 10}, {kDrive, 5},
                           // Swell: the strike turns bowed: slower, softer, and it sustains (Amp Sus +50 %).
                           {mac(0, 0) + 1, 100}, {mac(0, 1) + 1, 100}, {mac(0, 2), Move::kEnvSus}, {mac(0, 2) + 1, 50}};
        nor("NOR Glass Chimes", {&chimes});
        // Far Bells: tolling bells across the city: a deeper struck tone with a long fall, an octave-and-a-fifth
        // partial, sent far into the hall.
        const PV bells = {{kMaster, 1.9f}, {kOsc1Wave, 0}, {kOsc2Wave, 1}, {kOsc2Oct, 1}, {kOsc2Semi, 7},
                          {kOsc2Fine, 3}, {kOsc2Level, 20}, {kUnison, 2}, {kDetune, 6}, {kSpread, 60}, {kSubLevel, 10},
                          {kSubShape, 0}, {kNoiseLevel, 0}, {kFltMode, 0}, {kCutoff, 3000}, {kReso, 0},
                          {kFenvAmt, 2.0f}, {kFenvAtk, 3}, {kFenvFall, 2500}, {kFenvSus, 15}, {kEnvBite, 45},
                          {kVelBright, 50}, {kKeyTrack, 70}, {kAttack, 5}, {kAmpDecay, 7000}, {kAmpSus, 0},
                          {kRelCurve, -20}, {kRelease, 9000}, {kXfmAmt, 60}, {kXfmMode, 2}, {kXfmTone, 70},
                          {kM1Src, 0}, {kM1Src + 1, 0}, {kM1Src + 2, 0}, {kDroneVox, 2}, {kChordLvl, 25}, {kRoot, 1}, {kScale, 3}, {kRevSize, 100},
                          {kRevMix, 60}, {kRevPre, 40}, {kBloom, 80}, {kRevDamp, 40}, {kShimmer, 10}, {kDlyMix, 8},
                          {kDrive, 5}, {mac(0, 0) + 1, 100}, {mac(0, 1) + 1, 100}, {mac(0, 2), Move::kEnvSus},
                          {mac(0, 2) + 1, 40}};
        nor("NOR Far Bells", {&bells});
        // Alley Sax: one breathy synthetic sax per note: a square and a saw through a bright resonant filter that
        // opens with the breath, a lot of breath noise, a late vibrato; pressure bends the pitch a little (rock
        // the pad for a vibrato of your own) and opens POWER. Not a chord: play a melody.
        const PV sax = {{kMaster, 4.4f}, {kOsc1Wave, 3}, {kOsc1Level, 100}, {kOsc1Morph, 45}, {kOsc2Wave, 2},
                        {kOsc2Fine, 4}, {kOsc2Level, 50}, {kUnison, 2}, {kDetune, 5}, {kSpread, 40}, {kSubLevel, 10},
                        {kNoiseLevel, 16}, {kNoiseTone, 2500}, {kFltMode, 1}, {kCutoff, 1250}, {kReso, 35},
                        {kFenvAmt, 1.8f}, {kFenvAtk, 90}, {kFenvFall, 700}, {kFenvSus, 55}, {kEnvBite, 30},
                        {kVelBright, 75}, {kKeyTrack, 80}, {kAttack, 60}, {kRelease, 1800}, {kVlfoRate, 5.2f},
                        {kVlfoDelay, 0.45f}, {kM1Src + 2, 5}, {kDroneVox, 0}, {kChordLvl, 0}, {kRoot, 7},
                        {kScale, 1}, {kPrsDst2, Move::kPitch}, {kPrsAmt2, 12}, {kPrsGlide, 40},
                        {kRevSize, 75}, {kRevMix, 35}, {kBloom, 40}, {kEnsMix, 25}, {kDlyDiv, 9}, {kDlyFb, 30},
                        {kDlyMix, 18}, {kDrive, 30}};
        nor("NOR Alley Sax", {&sax});
        // Night Keys: electric-grand style keys: a bright struck tone (a saw and a triangle an octave up, a
        // little Cross FM for the tines' clang) that dies away while held and stops when let go, the vintage
        // ensemble for the chorus of the time, a short ping-pong and the hall.
        const PV keys = {{kMaster, 4.8f}, {kOsc1Wave, 2}, {kOsc1Level, 100}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                         {kOsc2Fine, 3}, {kOsc2Level, 45}, {kUnison, 2}, {kDetune, 8}, {kSpread, 60}, {kSubLevel, 25},
                         {kNoiseLevel, 2}, {kFltMode, 5}, {kCutoff, 1400}, {kReso, 10}, {kFenvAmt, 3.0f},
                         {kFenvAtk, 2}, {kFenvFall, 1200}, {kFenvSus, 30}, {kEnvBite, 55}, {kVelBright, 70},
                         {kKeyTrack, 90}, {kAttack, 3}, {kAmpDecay, 5500}, {kAmpSus, 0}, {kRelCurve, -40},
                         {kRelease, 450}, {kXfmAmt, 18}, {kXfmMode, 2}, {kXfmTone, 60}, {kM1Src, 0}, {kM1Src + 1, 0}, {kM1Src + 2, 0},
                         {kDroneVox, 0}, {kChordLvl, 0}, {kRoot, 5}, {kScale, 0}, {kEnsMix, 60}, {kEnsDepth, 55},
                         {kDlyDiv, 7}, {kDlyFb, 25}, {kDlyMix, 10}, {kRevSize, 70}, {kRevMix, 28}, {kBloom, 30},
                         {kDrive, 25}, {mac(0, 0) + 1, 100}, {mac(0, 1) + 1, 100}, {mac(0, 2), Move::kEnvSus},
                         {mac(0, 2) + 1, 50}};
        nor("NOR Night Keys", {&keys});
        // Undercity: a slow dark bass drone that pulses in half notes with the MPC tempo: the saws an octave down,
        // the sub forward, a deep warm filter, the low end in mono.
        const PV under = {{kMaster, -3.3f}, {kOsc1Oct, -1}, {kOsc2Oct, -1}, {kOsc2Fine, 8}, {kOsc2Level, 45},
                          {kUnison, 3}, {kDetune, 10}, {kSpread, 60}, {kSubLevel, 60}, {kCutoff, 420}, {kReso, 25},
                          {kFenvAmt, 1.5f}, {kFenvAtk, 600}, {kFenvFall, 3000}, {kFenvSus, 40}, {kEnvBite, 20},
                          {kAttack, 1500}, {kRelease, 8000}, {kM1Src, 0}, {kM1Src + 1, 0}, {kM1Src + 2, 0}, {kRoot, 4}, {kScale, 1},
                          {kDroneVox, 1}, {kChordLvl, 35}, {kPulseAmt, 55}, {kPulseDiv, 13}, {kPulseShape, 0},
                          {kPulseWidth, 50}, {kMonoBass, 1}, {kMonoFreq, 150.0f}, {kRevSize, 80}, {kRevMix, 32},
                          {kDlyMix, 6}, {kDrive, 30}};
        nor("NOR Undercity", {&under});
        // Night Engine: a darker drone that throbs like a far machine: a subharmonic an octave below, a slow
        // pumping pulse a bar long, the plant humming far away in the CITY.
        const PV engine = {{kMaster, -6.3f}, {kOsc1Oct, -1}, {kOsc2Wave, 3}, {kOsc2Oct, -1}, {kOsc2Fine, 5},
                           {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 12}, {kSpread, 70}, {kSubLevel, 45},
                           {kSubh1Div, 0}, {kSubh1Lvl, 35}, {kCutoff, 380}, {kReso, 30}, {kFenvAmt, 1.0f},
                           {kFenvAtk, 1500}, {kFenvSus, 50}, {kEnvBite, 10}, {kAttack, 2500}, {kRelease, 9000},
                           {kM1Src, 0}, {kM1Src + 1, 0}, {kM1Src + 2, 0}, {kRoot, 1}, {kScale, 3}, {kDroneVox, 6}, {kChordLvl, 35},
                           {kPulseAmt, 45}, {kPulseDiv, 15}, {kPulseShape, 3}, {kPulseWidth, 40}, {kMonoBass, 1},
                           {kMonoFreq, 150.0f}, {kCityOn, 1}, {kCityScene, 4}, {kCityLvl, 30}, {kCityTone, 35},
                           {kEvtRate, 4}, {kEvtMix, 30}, {kCityDist, 85}, {kCityWidth, 90}, {kRevSize, 90},
                           {kRevMix, 38}, {kDlyMix, 6}, {kDrive, 35}};
        nor("NOR Night Engine", {&engine});
    }

    // 1.48: the MPC's preset list in sound families (kProgOrder below); old projects are mapped.
    orderPrograms();

    // 1.14 Program Morph (appended after the programs were defined: the target choices are their
    // names). Not program values: a program change keeps Morph and its target.
    addParam(choiceParam("morphtgt",  "Morph Target", progNames_, 0));
    addParam(floatParam ("morph",     "Morph",       0.0f, 100.0f, 0.0f, "%", 0));
    // 1.15 Grain (appended after Morph; Grain Mix 0 = stage off). Defaults = kGrainDef (prog()).
    addParam(floatParam ("grainmix",  "Grain Mix",   0.0f, 100.0f, kGrainDef[0], "%", 0));
    addParam(logParam   ("grainsize", "Grain Size",  20.0f, 500.0f, kGrainDef[1], "ms", 0));
    addParam(logParam   ("graindens", "Grain Dens",  1.0f, 40.0f, kGrainDef[2], "/s", 1));
    addParam(choiceParam("grainpitch","Grain Pitch", {"0 st", "+12 st", "+7 st", "-12 st", "Random"}, (int)kGrainDef[3]));
    addParam(floatParam ("grainspray","Grain Spray", 0.0f, 100.0f, kGrainDef[4], "%", 0));
    addParam(floatParam ("grainsprd", "Grain Spread", 0.0f, 100.0f, kGrainDef[5], "%", 0));
    addParam(floatParam ("grainrev",  "Reverse",     0.0f, 100.0f, kGrainDef[6], "%", 0));
    addParam(boolParam  ("grainfrz",  "Grain Freeze", kGrainDef[7] != 0.0f));
    // 1.16 Freeze Mode (appended after Grain; not a program value, like Quality).
    addParam(choiceParam("freezemode", "Freeze Mode", {"Classic", "Spectral"}, 0));
    // 1.18 Sympathetic strings (appended after Freeze Mode; Str Mix 0 = stage off). Defaults = kStrDef.
    addParam(floatParam ("strmix",    "Str Mix",     0.0f, 100.0f, kStrDef[0], "%", 0));
    addParam(logParam   ("strdecay",  "Str Decay",   1.0f, 30.0f, kStrDef[1], "s", 1));
    addParam(floatParam ("strbright", "Str Bright",  0.0f, 100.0f, kStrDef[2], "%", 0));
    addParam(floatParam ("strspread", "Str Spread",  0.0f, 100.0f, kStrDef[3], "%", 0));
    addParam(choiceParam("strrange",  "Str Range",   {"1 Oct", "2 Oct", "3 Oct"}, (int)kStrDef[4]));
    addParam(floatParam ("strdetune", "Str Detune",  0.0f, 100.0f, kStrDef[5], "%", 0));
    // 1.20 Texture source (appended after Str Detune; Tex Mix 0 = stage off). Defaults = kTexDef.
    // Texture choices = the slot labels found by scan() (8 entries always: "Empty" = built-in texture).
    {
        std::vector<std::string> slots;
        for (int i = 0; i < TextureBank::kSlots; ++i) slots.push_back(texBank_.label[i]);
        addParam(floatParam ("texmix",    "Tex Mix",     0.0f, 100.0f, kTexDef[0], "%", 0));
        addParam(choiceParam("texslot",   "Texture",     slots, (int)kTexDef[1]));
        addParam(choiceParam("texpitch",  "Tex Pitch",   {"Key -12", "Key", "Key +12", "Fixed"}, (int)kTexDef[2]));
        addParam(floatParam ("texscan",   "Tex Scan",    0.0f, 100.0f, kTexDef[3], "%", 0));
        addParam(floatParam ("texpos",    "Tex Pos",     0.0f, 100.0f, kTexDef[4], "%", 0));
        addParam(logParam   ("texgrain",  "Tex Grain",   20.0f, 2000.0f, kTexDef[5], "ms", 0));
        addParam(floatParam ("textone",   "Tex Tone",    0.0f, 100.0f, kTexDef[6], "%", 0));
        addParam(floatParam ("texwidth",  "Tex Width",   0.0f, 100.0f, kTexDef[7], "%", 0));
    }
    // 1.22 Water (appended after Tex Width; WATER off = stage skipped). Defaults = kWaterDef.
    addParam(boolParam  ("wateron",   "WATER",        kWaterDef[0] != 0.0f));
    addParam(floatParam ("waterlvl",  "Water Level",  0.0f, 100.0f, kWaterDef[1], "%", 0));
    addParam(choiceParam("waterscene","Water Scene",  {"Drops", "Rain", "Cave", "Bubbles", "Ice"}, (int)kWaterDef[2]));
    addParam(floatParam ("waterdepth","Water Depth",  0.0f, 100.0f, kWaterDef[3], "%", 0));
    addParam(choiceParam("dropsrc",   "Drop Source",  {"Synth", "Real"}, (int)kWaterDef[4]));
    addParam(floatParam ("dropdens",  "Drop Density", 0.0f, 100.0f, kWaterDef[5], "%", 0));
    addParam(choiceParam("dropnotes", "Drop Notes",   {"Free", "Scale", "Chord"}, (int)kWaterDef[6]));
    addParam(floatParam ("sceneamt",  "Scene Amt",    0.0f, 100.0f, kWaterDef[7], "%", 0));
    addParam(choiceParam("waterbed",  "Bed",          {"Off", "Hiss", "Water"}, (int)kWaterDef[8]));
    addParam(floatParam ("bedlvl",    "Bed Level",    0.0f, 100.0f, kWaterDef[9], "%", 0));
    addParam(floatParam ("waves",     "Waves",        0.0f, 100.0f, kWaterDef[10], "%", 0));
    addParam(logParam   ("waveper",   "Wave Period",  4.0f, 16.0f, kWaterDef[11], "s", 1));
    addParam(floatParam ("abyss",     "Abyss",        0.0f, 100.0f, kWaterDef[12], "%", 0));
    addParam(floatParam ("sonar",     "Sonar",        0.0f, 100.0f, kWaterDef[13], "%", 0));
    addParam(floatParam ("submerge",  "Submerge",     0.0f, 100.0f, kWaterDef[14], "%", 0));
    addParam(floatParam ("waterwidth","Water Width",  0.0f, 100.0f, kWaterDef[15], "%", 0));
    // 1.23 MUTATE history (performance buttons: every press acts, never in programs or the sound).
    addParam(boolParam  ("mutback",   "MUT BACK",     false));
    addParam(boolParam  ("mutfwd",    "MUT FWD",      false));
    // 1.24 MUTATE locks (appended; Off = MUTATE as in 1.23).
    addParam(boolParam  ("mutlkosc",  "Lock Osc",     false));
    addParam(boolParam  ("mutlkflt",  "Lock Filter",  false));
    addParam(boolParam  ("mutlkfx",   "Lock FX",      false));
    addParam(boolParam  ("mutlkmod",  "Lock Mod",     false));
    // 1.25 Mono Bass (appended; Off = the 1.24 sound).
    addParam(boolParam  ("monobass",  "Mono Bass",    false));
    addParam(logParam   ("monofreq",  "Mono Freq",    40.0f, 400.0f, 120.0f, "Hz", 0));
    // 1.26 Pulse (appended; Pulse 0 = the 1.25 sound).
    addParam(floatParam ("pulseamt",  "Pulse",        0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("pulsediv",  "Pulse Div",    divisionNames(), 7));
    addParam(choiceParam("pulseshape","Pulse Shape",  {"Sine", "Gate", "Pluck", "Pump"}, 0));
    addParam(floatParam ("pulsewidth","Pulse Width",  5.0f, 95.0f, 50.0f, "%", 0));
    // 1.27 Strum (appended; Strum 0 = the 1.26 sound).
    addParam(floatParam ("strumamt",  "Strum",        0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("strummode", "Strum Mode",   {"Up", "Down", "Up/Down", "Random"}, 0));
    addParam(choiceParam("strumdiv",  "Strum Div",    divisionNames(), 10));
    addParam(floatParam ("strumring", "Strum Ring",   10.0f, 800.0f, 200.0f, "%", 0));
    // 1.31 multimode filter (appended; LP + Flt2 Off + Flt FM 0 = the 1.30 filter, bit for bit).
    addParam(choiceParam("fltmode",   "Flt Mode",     {"LP", "BP", "HP", "Notch", "Comb", "LP24 Warm"}, 0));   // 1.65: + LP24 Warm
    addParam(choiceParam("flt2mode",  "Flt2 Mode",    {"Off", "LP", "BP", "HP", "Notch"}, 0));
    addParam(floatParam ("flt2oct",   "Flt2 Offset",  -4.0f, 4.0f, 1.0f, "oct", 1));
    addParam(floatParam ("flt2reso",  "Flt2 Reso",    0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("fltroute",  "Flt Route",    {"Series", "Parallel"}, 0));
    addParam(floatParam ("fltfm",     "Flt FM",       0.0f, 100.0f, 0.0f, "%", 0));
    // 1.32 shimmer (appended; Shim Blend 0 + Normal = the 1.31 shimmer).
    addParam(floatParam ("shimblend", "Shim Blend",   0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("shimmode",  "Shim Mode",    {"Normal", "Reverse", "Swell", "Both"}, 0));
    // 1.33 subharmonics and polyrhythms (appended; levels 0 and 1:1 = the 1.32 sound).
    {
        std::vector<std::string> divs;
        for (int d = 2; d <= 16; ++d) divs.push_back("1/" + std::to_string(d));
        const std::vector<std::string> polys = {"1:1", "3:2", "4:3", "5:4", "5:3", "7:4", "2:3", "3:4", "4:5"};
        addParam(choiceParam("subh1div",  "Sub1 Div",     divs, 1));
        addParam(floatParam ("subh1lvl",  "Sub1 Level",   0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("subh2div",  "Sub2 Div",     divs, 2));
        addParam(floatParam ("subh2lvl",  "Sub2 Level",   0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("pulsepoly", "Pulse Poly",   polys, 0));
        addParam(choiceParam("strumpoly", "Strum Poly",   polys, 0));
    }
    // 1.34 Cross FM (appended; Cross FM 0 = the 1.33 sound).
    addParam(floatParam ("xfmamt",    "Cross FM",     0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("xfmmode",   "XFM Mode",     {"Pairs", "Chain", "Self"}, 0));
    addParam(floatParam ("xfmtone",   "XFM Tone",     0.0f, 100.0f, 60.0f, "%", 0));
    // 1.35 amp envelope (appended; Sustain 100 % + curves 0 = the 1.34 attack-release envelope).
    addParam(logParam   ("ampdec",    "Amp Decay",    10.0f, 30000.0f, 2000.0f, "ms", 0));
    addParam(floatParam ("ampsus",    "Amp Sustain",  0.0f, 100.0f, 100.0f, "%", 0));
    addParam(floatParam ("atkcurve",  "Atk Curve",    -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("relcurve",  "Rel Curve",    -100.0f, 100.0f, 0.0f, "%", 0));
    // 1.36 Water Sync (appended; Off = the free-running water of 1.22-1.35).
    addParam(choiceParam("watersync", "Water Sync",   {"Off", "1/4", "1/8", "1/16", "1/8T"}, 0));
    // 1.37 mod sources (appended; used only by a route that picks Chaos / Walk / Follow / Vox LFO).
    addParam(logParam   ("chaosrate", "Chaos Rate",   0.01f, 5.0f, 0.2f, "x", 2));
    addParam(logParam   ("walkrate",  "Walk Rate",    0.01f, 5.0f, 0.2f, "Hz", 2));
    addParam(logParam   ("followtime","Follow Time",  10.0f, 3000.0f, 300.0f, "ms", 0));
    addParam(floatParam ("followgain","Follow Gain",  0.0f, 100.0f, 50.0f, "%", 0));
    addParam(logParam   ("vlforate",  "VLFO Rate",    0.02f, 10.0f, 0.8f, "Hz", 2));
    addParam(choiceParam("vlfoshape", "VLFO Shape",   {"Sine", "Triangle"}, 0));
    // 1.38 macros (appended): four knobs, three routes each to any mod destination (Off / 0 % = none).
    for (int m = 1; m <= 4; ++m)
        addParam(floatParam(("macro" + std::to_string(m)).c_str(), ("Macro " + std::to_string(m)).c_str(), 0.0f, 100.0f, 0.0f, "%", 0));
    for (int m = 1; m <= 4; ++m)
        for (const char* r : {"A", "B", "C"})
        {
            const std::string n = std::to_string(m);
            addParam(choiceParam(("mac" + n + "dst" + r).c_str(), ("Mac" + n + " Dest " + r).c_str(), dsts, 0));
            addParam(floatParam (("mac" + n + "amt" + r).c_str(), ("Mac" + n + " Amt " + r).c_str(), -100.0f, 100.0f, 0.0f, "%", 0));
        }
    // 1.39 chord progression (appended; Off = the drone stays on the notes you play).
    addParam(choiceParam("progpat",   "Chord Prog",   {"Off", "I-IV", "I-V", "I-vi-IV-V", "I-IV-vi-V", "i-VI-III-VII",
                                                       "ii-V-I", "Circle", "Drift"}, 0));
    addParam(choiceParam("progbars",  "Prog Bars",    {"1 bar", "2 bars", "4 bars", "8 bars"}, 1));
    addParam(logParam   ("progglide", "Prog Glide",   10.0f, 8000.0f, 1500.0f, "ms", 0));
    // 1.40 looper (appended; Loop Off and no take = nothing runs). Loop / LOOP REC are performance
    // controls: a program change keeps them (see the late loop in parameterChanged).
    addParam(boolParam  ("loopon",    "Loop",         false));
    addParam(boolParam  ("looprec",   "LOOP REC",     false));
    addParam(choiceParam("loopbars",  "Loop Bars",    {"1 bar", "2 bars", "4 bars", "8 bars", "16 bars"}, 2));
    addParam(logParam   ("loopspeed", "Loop Speed",   25.0f, 200.0f, 100.0f, "%", 0));
    addParam(boolParam  ("looprev",   "Loop Rev",     false));
    addParam(floatParam ("looplvl",   "Loop Level",   0.0f, 100.0f, 70.0f, "%", 0));
    addParam(floatParam ("loopgrain", "Loop Grain",   0.0f, 100.0f, 0.0f, "%", 0));
    // 1.41 binaural space (appended; Off = the plain stereo pan of before).
    addParam(boolParam  ("binaural",  "Binaural",     false));
    addParam(floatParam ("bindepth",  "3D Depth",     0.0f, 100.0f, 70.0f, "%", 0));
    // 1.42 (appended; Parallel = the 1.39 progression: the whole drone moves by the degree's interval).
    addParam(choiceParam("progmode",  "Prog Mode",    {"Parallel", "Diatonic"}, 0));
    // 1.49 (appended; Off = 1.48): the instance's CPU budget (share of the audio block time) above which
    // it thins its unison / voices. A setting like Quality: kept on a program change, never morphed.
    addParam(choiceParam("cpuguard",  "CPU Guard",    {"Off", "60 %", "40 %", "25 %"}, 0));
    // 1.53 Black Hole (appended; Horizon 0 = the 1.52 sound, nothing runs). COLLAPSE is a performance
    // button (every press acts; a program change keeps it), Horizon is also a mod destination.
    addParam(floatParam ("horizon",   "Horizon",      0.0f, 100.0f, 0.0f, "%", 0));
    addParam(boolParam  ("collapse",  "COLLAPSE",     false));
    addParam(floatParam ("redshift",  "Redshift",     -12.0f, 0.0f, -12.0f, "st", 1));
    addParam(logParam   ("falltime",  "Fall Time",    5.0f, 60.0f, 20.0f, "s", 1));
    // 1.57 XY pad (appended; 0 % = at rest, every route from them adds 0): mod-matrix sources XY X / XY Y.
    // Performance positions: saved with the project, a program change brings them back to rest (late
    // program values, 0), MUTATE never moves them.
    addParam(floatParam ("xyx",       "XY X",         0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("xyy",       "XY Y",         0.0f, 100.0f, 0.0f, "%", 0));
    // 1.59 Sparks (appended; a program value, default 50 % = sparse): how many Hawking sparks the Black
    // Hole throws out (bhTick). 0 = none, 100 % = the 1.53..1.58 density. Not a mod destination.
    addParam(floatParam ("sparks",    "Sparks",       0.0f, 100.0f, 50.0f, "%", 0));
    // 1.60 live performance (appended; NebulaLive.h). Never program values (kNumLate stops before them):
    // a program change, Morph and MUTATE leave them alone. Every default is off / at rest.
    {
        const std::vector<std::string> slots = {"None", "1", "2", "3", "4", "5", "6", "7", "8"};
        const std::vector<std::string> curves = {"Linear", "Smooth", "Slow In", "Slow Out", "Hold"};
        addParam(choiceParam("scene",     "Scene",        slots, 0));
        addParam(boolParam  ("scenestore","STORE",        false));
        addParam(floatParam ("sceneglide","Scene Glide",  0.0f, 60.0f, 4.0f, "s", 1, 0.5f));
        addParam(boolParam  ("journey",   "JOURNEY",      false));
        addParam(boolParam  ("jrnyloop",  "Jrny Loop",    true));
        for (int k = 1; k <= 4; ++k)
            addParam(floatParam(("leg" + std::to_string(k) + "time").c_str(), ("Leg" + std::to_string(k) + " Time").c_str(),
                                1.0f, 20.0f, 5.0f, "min", 1, 0.6f));
        for (int k = 1; k <= 4; ++k)
            addParam(choiceParam(("leg" + std::to_string(k) + "curve").c_str(), ("Leg" + std::to_string(k) + " Curve").c_str(), curves, 1));
        addParam(choiceParam("quantize",  "Quantize",     {"Off", "1 Bar", "2 Bars", "4 Bars", "8 Bars"}, 0));
        addParam(boolParam  ("mutewater", "Mute Water",   false));
        addParam(boolParam  ("mutestars", "Mute Stars",   false));
        addParam(boolParam  ("mutegrain", "Mute Grain",   false));
        addParam(boolParam  ("mutestr",   "Mute Strings", false));
        addParam(boolParam  ("mutetex",   "Mute Texture", false));
        addParam(logParam   ("mutefade",  "Mute Fade",    0.1f, 10.0f, 2.0f, "s", 1));
        addParam(floatParam ("swellin",   "Swell In",     0.0f, 60.0f, 0.0f, "s", 0, 0.6f));
        addParam(boolParam  ("fadeout",   "FADE OUT",     false));
        addParam(logParam   ("fadetime",  "Fade Time",    5.0f, 120.0f, 30.0f, "s", 0));
        addParam(boolParam  ("safety",    "Safety",       false));
        addParam(floatParam ("seamless",  "Seamless",     0.0f, 30.0f, 0.0f, "s", 1, 0.5f));
        addParam(choiceParam("setlist",   "Set List",     slots, 0));
        // The eight favourites: a starting set across the families (any program can go in any slot).
        auto progAt = [&](const char* nm) {
            for (size_t i = 0; i < progNames_.size(); ++i) if (progNames_[i] == nm) return (int)i;
            return 0;
        };
        const char* favs[8] = {"NEB Soft Glow", "DRM Velvet Sky", "COS Deep Space Drone", "MEL Rainy Window",
                               "FRZ Still Aurora", "ABY Abyssal Tide", "MOV Breathing Cloud", "COS Event Horizon"};
        for (int k = 0; k < 8; ++k)
            addParam(choiceParam(("fav" + std::to_string(k + 1)).c_str(), ("Fav " + std::to_string(k + 1)).c_str(), progNames_, progAt(favs[k])));
        addParam(choiceParam("padnotes",  "Pad Notes",    {"Off", "C-2 (0)", "C-1 (12)", "C0 (24)", "C1 (36)", "C2 (48)"}, 0));
        addParam(choiceParam("ccmap",     "CC Map",       {"Off", "MPK 70-77", "CC 20-27", "CC 102-109"}, 0));
    }
    // 1.61 rhythm (appended; NebulaRhythm.h). Program values (rhyProg_), every default off: the 1.60 sound.
    {
        std::vector<std::string> hits = {"Off"};
        for (int k = 1; k <= 16; ++k) hits.push_back(std::to_string(k));
        addParam(floatParam ("stepgate",  "Step Gate",    0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("stepdiv",   "Step Div",     divisionNames(), 4));
        addParam(intParam   ("steps",     "Steps",        1, 16, 16));
        addParam(choiceParam("stepshape", "Step Shape",   {"Soft", "Hard"}, 0));
        addParam(floatParam ("swing",     "Swing",        50.0f, 75.0f, 50.0f, "%", 0));
        addParam(floatParam ("stepchance","Step Chance",  0.0f, 100.0f, 100.0f, "%", 0));
        addParam(floatParam ("human",     "Human",        0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("seqglide",  "Seq Glide",    0.0f, 100.0f, 20.0f, "%", 0));
        addParam(choiceParam("eucstars",  "Euc Stars",    hits, 0));
        addParam(choiceParam("eucdrops",  "Euc Drops",    hits, 0));
        addParam(choiceParam("eucsparks", "Euc Sparks",   hits, 0));
        addParam(intParam   ("eucrot",    "Euc Rotate",   0, 15, 0));
        addParam(floatParam ("duck",      "Duck",         0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("duckdiv",   "Duck Div",     {"1/2", "1/4", "1/8", "1/16"}, 1));
        addParam(choiceParam("duckshape", "Duck Shape",   {"Soft", "Pump", "Breath"}, 0));
        addParam(choiceParam("arppat",    "Arp Pattern",  {"As Mode", "Converge", "Diverge", "Thumb", "Pinky", "Skip"}, 0));
        addParam(floatParam ("ratchet",   "Ratchet",      0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("arpchance", "Arp Chance",   0.0f, 100.0f, 100.0f, "%", 0));
        addParam(floatParam ("accent",    "Accent",       0.0f, 100.0f, 0.0f, "%", 0));
        for (int k = 0; k < 16; ++k)
            addParam(floatParam(("step" + std::to_string(k + 1)).c_str(), ("Step " + std::to_string(k + 1)).c_str(),
                                0.0f, 100.0f, kRhyDef[kStepLvl1 - kRhyFirst + k], "%", 0));
    }
    // 1.62 Cosmos (appended; NebulaCosmos.h). Program values (the tail of rhyProg_), COSMOS Off: the 1.61 sound.
    {
        std::vector<std::string> hits = {"Off"};
        for (int k = 1; k <= 16; ++k) hits.push_back(std::to_string(k));
        addParam(boolParam  ("cosmos",    "COSMOS",       false));
        addParam(floatParam ("coslvl",    "Cosmos Level", 0.0f, 100.0f, kCosDef[1], "%", 0));
        addParam(floatParam ("coskey",    "Cosmos Key",   0.0f, 100.0f, kCosDef[2], "%", 0));
        addParam(floatParam ("coswidth",  "Cosmos Width", 0.0f, 100.0f, kCosDef[3], "%", 0));
        addParam(floatParam ("whistlers", "Whistlers",    0.0f, 100.0f, kCosDef[4], "%", 0));
        addParam(floatParam ("whisfall",  "Whistle Fall", 0.5f, 6.0f, kCosDef[5], "s", 1));
        addParam(floatParam ("magchorus", "Mag Chorus",   0.0f, 100.0f, kCosDef[6], "%", 0));
        addParam(floatParam ("chorusrise","Chorus Rise",  0.0f, 100.0f, kCosDef[7], "%", 0));
        addParam(floatParam ("pulsar",    "Pulsar",       0.0f, 100.0f, kCosDef[8], "%", 0));
        addParam(choiceParam("pulsarrate","Pulsar Rate",  {"0.25 Hz", "0.5 Hz", "CP 1919", "1 Hz", "2 Hz", "4 Hz", "Vela", "Crab"}, 2));
        addParam(choiceParam("eucpulsar", "Euc Pulsar",   hits, 0));
        addParam(floatParam ("pulsartone","Pulsar Tone",  0.0f, 100.0f, kCosDef[11], "%", 0));
        addParam(floatParam ("coshiss",   "Cosmic Hiss",  0.0f, 100.0f, kCosDef[12], "%", 0));
        addParam(floatParam ("cosstatic", "Radio Static", 0.0f, 100.0f, kCosDef[13], "%", 0));
        addParam(floatParam ("costone",   "Cosmos Tone",  0.0f, 100.0f, kCosDef[14], "%", 0));
        addParam(boolParam  ("mutecosmos","Mute Cosmos",  false));   // live (isLive): never in a program or scene
        // 1.63 Init Layer (live): a tap on a MIXER pad resets that layer's settings to their defaults (its
        // switch / level and its mute stay), then the parameter goes back to None (NebulaLive.h).
        addParam(choiceParam("initlayer", "Init Layer",   {"None", "Water", "Stars", "Grain", "Strings", "Texture", "Cosmos", "City"}, 0));   // 1.67: + City
    }
    // 1.64 extras (plan 2026-12-03, phase 3b). Mut Dir: a MUTATE setting (never in a program or a scene).
    // Tide / Endless / Satellite: program values (the tail of rhyProg_), every default off: the 1.63 sound.
    {
        addParam(choiceParam("mutdir",    "Mut Dir",      {"Random", "Darker", "Brighter", "Wider", "Calmer", "Livelier"}, 0));
        addParam(logParam   ("tidetime",  "Tide Time",    1.0f, 60.0f, kX3Def[0], "min", 0));
        addParam(choiceParam("tidebars",  "Tide Bars",    {"Free", "8 Bars", "16 Bars", "32 Bars", "64 Bars", "128 Bars", "256 Bars"}, (int)kX3Def[1]));
        addParam(floatParam ("endless",   "Endless",      0.0f, 100.0f, kX3Def[2], "%", 0));
        addParam(choiceParam("enddir",    "Endless Dir",  {"Rise", "Fall"}, (int)kX3Def[3]));
        addParam(logParam   ("endtime",   "Endless Time", 4.0f, 120.0f, kX3Def[4], "s", 0));
        addParam(choiceParam("endmode",   "Endless Mode", {"Glide", "Scale"}, (int)kX3Def[5]));
        addParam(floatParam ("satellite", "Satellite",    0.0f, 100.0f, kX3Def[6], "%", 0));
        addParam(logParam   ("satpace",   "Sat Pace",     1.0f, 30.0f, kX3Def[7], "s", 1));
        addParam(floatParam ("satglide",  "Sat Glide",    0.0f, 100.0f, kX3Def[8], "%", 0));
        addParam(choiceParam("satrange",  "Sat Range",    {"1 Oct", "2 Oct", "3 Oct"}, (int)kX3Def[9]));
    }
    // 1.65 brass voice (plan 2026-12-04, phase 1). Program values (the tail of rhyProg_ goes on), every default = the
    // 1.64 sound: Sub Shape Sine, Flt Env Amt 0 (the envelope moves nothing), Vel Bright 0, Key Track 0, VLFO Delay 0.
    {
        addParam(choiceParam("subshape",  "Sub Shape",    {"Sine", "Parabola"}, (int)x4Def(kSubShape)));
        addParam(floatParam ("fenvamt",   "Flt Env Amt",  -5.0f, 5.0f, x4Def(kFenvAmt), "oct", 1));
        addParam(logParam   ("fenvatk",   "Flt Env Atk",  1.0f, 20000.0f, x4Def(kFenvAtk), "ms", 0));
        addParam(logParam   ("fenvfall",  "Flt Env Fall", 10.0f, 20000.0f, x4Def(kFenvFall), "ms", 0));
        addParam(floatParam ("fenvsus",   "Flt Env Sus",  0.0f, 100.0f, x4Def(kFenvSus), "%", 0));
        addParam(floatParam ("envbite",   "Env Bite",     0.0f, 100.0f, x4Def(kEnvBite), "%", 0));
        addParam(floatParam ("velbright", "Vel Bright",   0.0f, 100.0f, x4Def(kVelBright), "%", 0));
        addParam(floatParam ("keytrack",  "Key Track",    0.0f, 100.0f, x4Def(kKeyTrack), "%", 0));
        addParam(floatParam ("vlfodelay", "VLFO Delay",   0.0f, 2.0f, x4Def(kVlfoDelay), "s", 2));
    }
    // 1.66 effects (plan 2026-12-04, phase 2). Program values (the tail of rhyProg_ goes on), every default = the 1.65
    // sound: Dly Mode Stereo, Dly Sat 0 (clean repeats), Ens Mode Normal. Rev Mode's third choice (Vast) is above.
    {
        addParam(choiceParam("dlymode",   "Dly Mode",     {"Stereo", "Ping-Pong"}, (int)x4Def(kDlyMode)));
        addParam(floatParam ("dlysat",    "Dly Sat",      0.0f, 100.0f, x4Def(kDlySat), "%", 0));
        addParam(choiceParam("ensmode",   "Ens Mode",     {"Normal", "Vintage"}, (int)x4Def(kEnsMode)));
    }
    // 1.67 City (plan 2026-12-04, phase 3; NebulaCity.h). Program values (the tail of rhyProg_ goes on), CITY Off:
    // the 1.66 sound. The flying car is FLYBY, the static Radio Static, rain and thunder WATER: not rebuilt here.
    {
        addParam(boolParam  ("city",      "CITY",         false));
        addParam(floatParam ("citylvl",   "City Level",   0.0f, 100.0f, x4Def(kCityLvl), "%", 0));
        addParam(choiceParam("cityscene", "City Scene",   {"Traffic", "Crowd", "Wind", "Holo Hum", "Plant", "Neon Buzz", "Rooftop"},
                             (int)x4Def(kCityScene)));
        addParam(floatParam ("citytone",  "City Tone",    0.0f, 100.0f, x4Def(kCityTone), "%", 0));
        addParam(floatParam ("evtrate",   "Event Rate",   0.0f, 100.0f, x4Def(kEvtRate), "%", 0));
        addParam(floatParam ("evtmix",    "Event Mix",    0.0f, 100.0f, x4Def(kEvtMix), "%", 0));
        addParam(floatParam ("citydist",  "Distance",     0.0f, 100.0f, x4Def(kCityDist), "%", 0));
        addParam(floatParam ("citywidth", "City Width",   0.0f, 100.0f, x4Def(kCityWidth), "%", 0));
        addParam(boolParam  ("mutecity",  "Mute City",    false));   // live (isLive): never in a program or scene
    }
    // 1.73 SOUNDS page (appended; live). Sound's default is None on purpose: the old-project resets write defaults,
    // and None never changes the program.
    {
        std::vector<std::string> types(nebsounds::kTypeNames, nebsounds::kTypeNames + nebsounds::kTypes), slots = {"None"};
        for (int k = 1; k <= nebsounds::kSndSlots; ++k) slots.push_back(std::to_string(k));
        addParam(choiceParam("sndtype",   "Sound Type",   types, nebsounds::kTypes - 1));   // where Start Here is
        addParam(choiceParam("sndpage",   "Sound Page",   {"Page 1", "Page 2", "Page 3"}, 0));
        addParam(choiceParam("sound",     "Sound",        slots, 0));
    }
    // 1.74 DUO (appended; live).
    {
        int deep = 0;
        for (size_t i = 0; i < progNames_.size(); ++i) if (progNames_[i] == "COS Deep Space Drone") deep = (int)i;
        addParam(boolParam  ("duo",       "DUO",          false));
        addParam(choiceParam("duochords", "DUO Chords",   {"Left Hand", "Pads", "Auto", "Follow"}, 0));   // 1.75: + Auto, Follow
        addParam(intParam   ("duosplit",  "DUO Split",    36, 84, 60));
        addParam(choiceParam("bedchord",  "BED Chord",    {"Off", "1", "2", "3", "4", "5", "6", "7", "Open"}, 1));
        addParam(boolParam  ("pedal",     "Pedal",        true));
        addParam(logParam   ("bedglide",  "Chord Glide",  50.0f, 10000.0f, 1500.0f, "ms", 0));
        addParam(floatParam ("drama",     "Drama",        0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("makeroom",  "Make Room",    0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("bedvol",    "BED Volume",   -40.0f, 6.0f, -4.0f, "dB", 1));
        addParam(intParam   ("bedoct",    "BED Octave",   -1, 1, 0));
        addParam(choiceParam("bedprog",   "BED Sound",    progNames_, deep));
        addParam(choiceParam("sndfor",    "Sound For",    {"SOLO", "BED"}, 0));
    }
    // 1.75 DUO leads itself (appended; live).
    {
        std::vector<std::string> progs, pairs{"None"};
        for (const auto& p : nebduo::kProgressions) progs.push_back(p.name);
        for (const auto& p : nebduo::kPairs) pairs.push_back(p.name);
        addParam(choiceParam("duoprog",   "Progression",  progs, 0));
        addParam(choiceParam("duobars",   "Chord Bars",   {"1 Bar", "2 Bars", "4 Bars", "8 Bars"}, 1));
        addParam(choiceParam("duopair",   "DUO Pair",     pairs, 0));
        pairInit();
    }
    // 1.76 modulation examples (appended; live).
    {
        std::vector<std::string> ex{"None"};
        for (const auto& x : nebex::kEx) ex.push_back(x.name);
        addParam(choiceParam("modex",     "Example",      ex, 0));
        addParam(choiceParam("modexin",   "Example In",   {"None", "Mod 1", "Mod 2", "Mod 3", "Mod 4", "Mod 5", "Mod 6", "No room"}, 0));
        addParam(boolParam  ("modexkeep", "KEEP",         false));
    }
    // 1.77 DUO: SET AS BED, EDIT (appended; live).
    addParam(boolParam  ("setbed",    "SET AS BED",   false));
    addParam(choiceParam("duoedit",   "EDIT",         {"SOLO", "BED"}, 0));
    addParam(boolParam  ("newchord",  "NEW CHORD",    false));
    addParam(choiceParam("bedfrom",   "Chords By",    {"As Played", "Left Hand", "Pads", "Auto"}, 0));
    addParam(choiceParam("duoview",   "DUO View",     {"Off", "SOLO", "BED"}, 0));
    if (numParams() != kNumParams) mpc::log("Nebula: parameter count mismatch");
    soundInit();
    liveInit();   // 1.60: which parameters a scene / a program glide moves (NebulaLive.h)

    // B = what selecting the program sets: its values before Quality + its Colour values (the
    // 1.13 Sync params are discrete). Morphed: every continuous (Float) parameter a program sets.
    // Not morphed (stay A): waves, octaves, semitones, Unison, Voices, HOLD / Hold Mode / RELEASE,
    // Dly Sync / Div, Freeze, Evo Freeze, Orbit / Orbit Len, the buttons, harmony choices (Drone
    // Voices, Voicing, Chord Oct, Root, Scale, Tuning, Planet), LFO shapes, mod sources /
    // destinations, Fly Dir / Source / Note, CONSTELL, Star Sync / Div / Notes / Range / Oct,
    // Express destinations, Press Curve, Rev Mode, Shim Intvl, Quality, Mutate, Out L / R, Freeze Mode,
    // LFO / Orbit Sync and Div, Morph Target / Morph. Mod-matrix and Express depths are routed:
    // they morph to B's depth only where A and B share the route, else they fade out.
    morph_.init(*this, kNumParams, (int)progVals_.size());
    for (int g = 0; g < (int)progVals_.size(); ++g)
    {
        for (int i = 0; i < kQuality; ++i) morph_.setValue(*this, g, i, progVals_[(size_t)g][(size_t)i]);
        for (int k = 0; k < kNumColour; ++k) morph_.setValue(*this, g, kVowel + k, colProg_[(size_t)g][(size_t)k]);
        for (int k = 0; k < kNumGrain; ++k) morph_.setValue(*this, g, kGrainMix + k, grainProg_[(size_t)g][(size_t)k]);
        for (int k = 0; k < kNumStr; ++k) morph_.setValue(*this, g, kStrMix + k, strProg_[(size_t)g][(size_t)k]);
        for (int k = 0; k < kNumTex; ++k) morph_.setValue(*this, g, kTexMix + k, texProg_[(size_t)g][(size_t)k]);
        for (int k = 0; k < kNumWater; ++k) morph_.setValue(*this, g, kWaterOn + k, waterProg_[(size_t)g][(size_t)k]);
        for (int k = 0; k < kNumLate; ++k)
            if (kLateFirst + k != kLoopOn && kLateFirst + k != kLoopRec && kLateFirst + k != kCpuGuard && kLateFirst + k != kCollapse)   // 1.40: performance, kept; 1.49: a setting
                morph_.setValue(*this, g, kLateFirst + k, lateProg_[(size_t)g][(size_t)k]);
        for (int k = 0; k < kNumTail; ++k) morph_.setValue(*this, g, tailParam(k), rhyProg_[(size_t)g][(size_t)k]);   // 1.61 (1.62: + Cosmos; 1.64: + extras)
    }
    // 1.15: the continuous Grain params morph too (Grain Pitch / Grain Freeze are discrete: stay A).
    // 1.18: so do the continuous Strings params (Str Range is discrete: stays A).
    // 1.20: and the continuous Texture params (Texture / Tex Pitch are discrete: stay A).
    // 1.22: and the continuous Water params (WATER, Scene, Drop Source / Notes, Bed: stay A).
    // 1.25: and the late ones (Mono Freq, Pulse, Pulse Width, Strum, Strum Ring; Mono Bass, Pulse Div / Shape,
    // Strum Mode / Div: stay A).
    for (int i = 0; i < kNumParams; ++i)
        if ((i < kQuality || (i >= kVowel && i < kVowel + kNumColour) || (i >= kGrainMix && i < kLiveFirst) || isTail(i))   // 1.61: + rhythm (1.62: + Cosmos; 1.64: + extras)
            && param(i).kind == mpc::Param::Kind::Float)
            morph_.morphParam(i);
    for (int s = 0; s < Move::kSlots; ++s) morph_.route(*this, kM1Src + 3 * s + 2, kM1Src + 3 * s, kM1Src + 3 * s + 1);
    for (int r = 0; r < 4; ++r) morph_.route(*this, kPrsDst1 + 2 * r + 1, kPrsDst1 + 2 * r, -1);
}

// ---- 1.48 program order --------------------------------------------------
// The programs are defined above in the order they were added (1.0 .. 1.42: the program numbers of
// 1.47 and older). The MPC lists them in this order instead: "Start Here" (Init Nebula, still
// program 0: a new instance sounds the same), then the families. The core engine first (NEB, then
// the moods DRM / COS / MEL / FRZ / ABY, MOV movement, EXP expression: Start Here is their Init),
// then one family per engine stage, each opened by its Init. Only the order and these names change;
// every program sounds as before. A project or preset saved by 1.47 or older (schema < 38) stores
// the old numbers: loadExtraState() maps its program and Morph Target through legacyProg_.
// {name in the definitions above, name in the list (nullptr = the same)}
static const struct ProgOrder { const char* from; const char* to; } kProgOrder[] = {
    {"Init Nebula", "Start Here"},
    {"Soft Glow", "NEB Soft Glow"}, {"Faded Memory", "NEB Faded Memory"}, {"Shimmer Halo", "NEB Shimmer Halo"},
    {"DRM Orbit Pad", nullptr}, {"DRM Glass Nebula", nullptr}, {"DRM Stardust Pluck", nullptr},
    {"DRM Velvet Sky", nullptr}, {"DRM Lullaby Arp", nullptr}, {"DRM Pulse Clouds", nullptr},
    {"COS Deep Space Drone", nullptr}, {"COS Event Horizon", nullptr}, {"COS Cosmic Choir", nullptr},
    {"COS Lush Horizon", nullptr}, {"COS Pulsar", nullptr}, {"COS Quasar Arp", nullptr},
    {"MEL Lost Signal", nullptr}, {"MEL Faded Postcard", nullptr}, {"MEL Old Observatory", nullptr},
    {"MEL Rainy Window", nullptr}, {"MEL Broken Radio", nullptr}, {"MEL Strummed Letter", nullptr},
    {"FRZ Frozen Moon", nullptr}, {"FRZ Ice Cathedral", nullptr}, {"FRZ Still Aurora", nullptr},
    {"FRZ Glacier Hymn", nullptr}, {"FRZ Crystal Arp", nullptr}, {"FRZ Frozen Pulse", nullptr},
    {"ABY Solar Wind", nullptr}, {"ABY Dark Matter", nullptr}, {"ABY Abyssal Tide", nullptr},
    {"ABY Sunken Choir", nullptr}, {"ABY Sonar Pulse", nullptr}, {"ABY Deep Strum", nullptr},
    {"MOV Gravity Well", nullptr}, {"MOV Comet Trail", nullptr}, {"MOV Tidal Pulse", nullptr},
    {"MOV Drifting Moons", nullptr}, {"MOV Breathing Cloud", nullptr}, {"MOV Tidal Strings", nullptr},
    {"MOV Vowel Tide", nullptr}, {"MOV Strange Attractor", nullptr}, {"MOV Wandering Choir", nullptr},
    {"MOV Breathing Space", nullptr}, {"MOV Voice Swarm", nullptr}, {"MOV Binaural Orbit", nullptr},
    {"MOV Headphone Flyby", nullptr},
    {"EXP Breath Pad", nullptr}, {"EXP Swell Choir", nullptr}, {"EXP Wind Organ", nullptr},
    {"EXP Pressure Glow", nullptr}, {"EXP Cloud Breath", nullptr},
    {"SHM Init", nullptr}, {"SHM Fifth Heaven", nullptr}, {"SHM Reverse Cathedral", nullptr},
    {"SHM Swell Choir", nullptr}, {"SHM Undertow", nullptr},
    {"COL Init", nullptr}, {"COL Cosmic Choir", nullptr}, {"COL Glass Resonance", nullptr},
    {"COL Vowel Dusk", nullptr}, {"COL Singing Bowls", nullptr},
    {"GRN Init", nullptr}, {"GRN Stardust Cloud", nullptr}, {"GRN Octave Halo", nullptr},
    {"GRN Reverse Tides", nullptr}, {"GRN Glitter Rain", nullptr}, {"GRN Pulse Grain", nullptr},
    {"SYM Init", nullptr}, {"SYM Taraf Dawn", nullptr}, {"SYM Glass Harp", nullptr}, {"SYM Dusk Strings", nullptr},
    {"TEX Init", nullptr}, {"TEX Choir Veil", nullptr}, {"TEX Organ Memory", nullptr},
    {"TEX Bell Garden", nullptr}, {"TEX Choir Steps", nullptr}, {"TEX Scan Drift", nullptr},
    {"WTR Init", nullptr}, {"WTR Raindrops", nullptr}, {"WTR Shoreline", nullptr}, {"WTR Rain Garden", nullptr},
    {"WTR Cave Drips", nullptr}, {"WTR Abyssal", nullptr}, {"WTR Ice Lake", nullptr}, {"WTR Sync Drops", nullptr},
    {"STR Init", nullptr}, {"STR Constellation", nullptr}, {"STR Distant Lights", nullptr},
    {"STR Night Bells", nullptr}, {"STR Lush Starfield", nullptr},
    {"ARP Init", nullptr}, {"ARP Harp of Saturn", nullptr}, {"ARP Slow Strum", nullptr}, {"ARP Music Box", nullptr},
    {"ARP Random Stars", nullptr}, {"ARP Glass Steps", nullptr}, {"ARP Dark Pluck", nullptr},
    {"ARP Rain Arp", nullptr}, {"ARP Strings Harp", nullptr},
    {"PLS Init", nullptr}, {"PLS Heartbeat Nebula", nullptr}, {"PLS Tape Gate", nullptr},
    {"PLS Pluck Sequence", nullptr}, {"PLS Pump Horizon", nullptr}, {"PLS Slow Breath", nullptr},
    {"PLS Ice Stutter", nullptr}, {"PLS Dub Chord", nullptr}, {"PLS Breathing Gate", nullptr},
    {"PLY Three Over Two", "PLS Three Over Two"}, {"PLY Five Four Harp", "PLS Five Four Harp"},
    {"SUB Init", nullptr}, {"SUB Deep Floor", nullptr}, {"SUB Club Drone", nullptr}, {"SUB Vinyl Night", nullptr},
    {"SUB Pressure Wave", nullptr}, {"SUB Earth Choir", nullptr},
    {"SBH Init", nullptr}, {"SBH Undertone Choir", nullptr}, {"SBH Rhythm Divider", nullptr},
    {"FLT Init", nullptr}, {"FLT Comb Cathedral", nullptr}, {"FLT Vowel Twins", nullptr},
    {"FLT Notch Drift", nullptr}, {"FLT FM Growl", nullptr},
    {"XFM Init", nullptr}, {"XFM Lyra Storm", nullptr}, {"XFM Chain Drone", nullptr},
    {"XFM Self Bells", nullptr}, {"XFM Iron Choir", nullptr},
    {"ENV Init", nullptr}, {"ENV Swell Choir", nullptr}, {"ENV Bowed Glass", nullptr},
    {"ENV Pluck Harp", nullptr}, {"ENV Breath Fade", nullptr},
    {"MAC Init", nullptr}, {"MAC Dawn Ritual", nullptr}, {"MAC Storm Front", nullptr},
    {"PRG Init", nullptr}, {"PRG Pop Drone", nullptr}, {"PRG Minor Saga", nullptr}, {"PRG Circle Bells", nullptr},
    {"PRG Diatonic Keys", nullptr}, {"PRG Diatonic Minor", nullptr}, {"PRG Diatonic Circle", nullptr},
    {"LOOP Init", nullptr}, {"LOOP Half Cloud", nullptr}, {"LOOP Reverse Tide", nullptr},
    // 1.54: the Black Hole family, after the existing 148 (their numbers unchanged).
    {"BHL Init", nullptr}, {"BHL Slow Fall", nullptr}, {"BHL Accretion Disk", nullptr}, {"BHL Hawking Sparks", nullptr},
    {"BHL White Hole", nullptr}, {"BHL Spaghetti", nullptr}, {"BHL Event Horizon", nullptr}, {"BHL Singularity", nullptr},
    // 1.62: the Cosmos family, after the existing 156 (their numbers unchanged).
    {"CSM Init", nullptr}, {"CSM Whistler Night", nullptr}, {"CSM Dawn Chorus", nullptr}, {"CSM Pulsar Clock", nullptr},
    {"CSM Deep Field", nullptr}, {"CSM Shortwave Ghosts", nullptr},
    {"TOUR Gate and Duck", nullptr}, {"TOUR Euclid Sky", nullptr}, {"TOUR Cosmos Radio", nullptr},   // 1.63
    {"TOUR Arp Steps", nullptr}, {"TOUR Black Hole", nullptr}, {"TOUR Step Cloud", nullptr},
    // 1.68: the DST family, after TOUR (numbers 168-179; the existing 168 unchanged).
    {"DST Colony Brass", nullptr}, {"DST Neon Tower", nullptr}, {"DST Pyramid Hall", nullptr},
    {"DST Last Sunrise", nullptr}, {"DST Skyline", nullptr}, {"DST Deep Sector", nullptr}, {"DST Acid Sky", nullptr},
    {"DST Soft Horns", nullptr}, {"DST Frozen Glass", nullptr}, {"DST Midnight Reed", nullptr},   // 1.71: renamed and
    {"DST Ghost Voices", nullptr}, {"DST Polar Bells", nullptr},                                       // rewritten (were
    // Rooftop Rain, Frozen Rain, Night Flyby, Neon Market, Refinery Flame); 1.71: three more (180-182).
    {"DST Memory Strings", nullptr}, {"DST Final Flight", nullptr}, {"DST Cathedral Voices", nullptr},
    // 1.70: the SKY family, after DST (numbers 180-187; 183-190 since 1.71).
    {"SKY Endless Rise", nullptr}, {"SKY Endless Fall", nullptr}, {"SKY Shepard Stairs", nullptr},
    {"SKY Satellite", nullptr}, {"SKY Night Orbit", nullptr}, {"SKY Tide Swell", nullptr},
    {"SKY Long Tide", nullptr}, {"SKY Ascension", nullptr},
    // 1.78: the NOR family, after SKY (numbers 191-200).
    {"NOR Wet Asphalt", nullptr}, {"NOR Rooftop Vigil", nullptr}, {"NOR Slow Descent", nullptr},
    {"NOR Last Ember", nullptr}, {"NOR Glass Chimes", nullptr}, {"NOR Far Bells", nullptr},
    {"NOR Alley Sax", nullptr}, {"NOR Night Keys", nullptr}, {"NOR Undercity", nullptr},
    {"NOR Night Engine", nullptr},
};

inline void Nebula::orderPrograms()
{
    // order[new] = old (definition index). A program missing from the table keeps its place after
    // the listed ones (never dropped), so a new program can never vanish from the MPC's list.
    const int n = (int)progNames_.size();
    std::vector<int> order;
    std::vector<std::string> names;
    std::vector<char> used((size_t)n, 0);
    for (const ProgOrder& o : kProgOrder)
        for (int i = 0; i < n; ++i)
            if (!used[(size_t)i] && progNames_[(size_t)i] == o.from)
            {
                used[(size_t)i] = 1; order.push_back(i); names.push_back(o.to ? o.to : o.from);
                break;
            }
    for (int i = 0; i < n; ++i)
        if (!used[(size_t)i]) { order.push_back(i); names.push_back(progNames_[(size_t)i]); }
    legacyProg_.assign((size_t)n, 0);
    for (int k = 0; k < n; ++k) legacyProg_[(size_t)order[(size_t)k]] = k;
    auto permute = [&](auto& vec) { auto c = vec; for (int k = 0; k < n; ++k) vec[(size_t)k] = c[(size_t)order[(size_t)k]]; };
    permute(colProg_); permute(grainProg_); permute(strProg_); permute(texProg_);
    permute(waterProg_); permute(lateProg_); permute(rhyProg_); permute(progVals_);
    progNames_ = names;
    for (int k = 0; k < n; ++k) addProgram(progNames_[(size_t)k].c_str(), progVals_[(size_t)k]);
}

// ---- helpers -------------------------------------------------------------
inline void Nebula::prog(const char* name, const std::vector<std::pair<int, float>>& ov)
{
    // 1.9: programs stop before Quality, so selecting a program never changes the Quality of
    // the instance (the framework sets only the values a program has). 1.10: the Colour
    // parameters come after Quality; their program values live in colProg_ and
    // parameterChanged() applies them at the end of the program's writes (every program has
    // them: default = Colour off).
    std::vector<float> v((size_t)kQuality);
    for (int i = 0; i < kQuality; ++i) v[(size_t)i] = param(i).def;
    std::array<float, kNumColour> col;
    for (int k = 0; k < kNumColour; ++k) col[(size_t)k] = param(kVowel + k).def;
    // 1.15: Grain values (params added after the programs: defaults from kGrainDef).
    std::array<float, kNumGrain> grn;
    for (int k = 0; k < kNumGrain; ++k) grn[(size_t)k] = kGrainDef[k];
    // 1.18: Strings values (defaults from kStrDef: Strings off).
    std::array<float, kNumStr> str;
    for (int k = 0; k < kNumStr; ++k) str[(size_t)k] = kStrDef[k];
    // 1.20: Texture values (defaults from kTexDef: Texture off).
    std::array<float, kNumTex> tex;
    for (int k = 0; k < kNumTex; ++k) tex[(size_t)k] = kTexDef[k];
    // 1.22: Water values (defaults from kWaterDef: Water off).
    std::array<float, kNumWater> wat;
    for (int k = 0; k < kNumWater; ++k) wat[(size_t)k] = kWaterDef[k];
    // 1.25+: late values (defaults: every late feature off).
    std::vector<float> late((size_t)kNumLate);
    for (int k = 0; k < kNumLate; ++k) late[(size_t)k] = kLateDef[k];
    // 1.61: rhythm values (defaults from kRhyDef: every rhythm feature off).
    std::vector<float> rhy((size_t)kNumTail);
    for (int k = 0; k < kNumTail; ++k) rhy[(size_t)k] = tailDef(k);   // 1.62: + the Cosmos defaults
    // 1.7 Express, same in every factory program (a program may override them):
    // press harder = brighter and wetter; wheel up = more shimmer and width.
    v[(size_t)kPrsAmt1] = 35.0f;   // -> Cutoff
    v[(size_t)kPrsAmt2] = 25.0f;   // -> Rev Send
    v[(size_t)kWhlAmt1] = 50.0f;   // -> Shimmer
    v[(size_t)kWhlAmt2] = 30.0f;   // -> Width
    for (const auto& p : ov)
    {
        if (p.first < kQuality) v[(size_t)p.first] = p.second;
        else if (p.first >= kVowel && p.first < kVowel + kNumColour) col[(size_t)(p.first - kVowel)] = p.second;
        else if (p.first >= kGrainMix && p.first < kGrainMix + kNumGrain) grn[(size_t)(p.first - kGrainMix)] = p.second;
        else if (p.first >= kStrMix && p.first < kStrMix + kNumStr) str[(size_t)(p.first - kStrMix)] = p.second;
        else if (p.first >= kTexMix && p.first < kTexMix + kNumTex) tex[(size_t)(p.first - kTexMix)] = p.second;
        else if (p.first >= kWaterOn && p.first < kWaterOn + kNumWater) wat[(size_t)(p.first - kWaterOn)] = p.second;
        else if (p.first >= kLateFirst && p.first < kLiveFirst) late[(size_t)(p.first - kLateFirst)] = p.second;
        else if (isTail(p.first)) rhy[(size_t)tailIdx(p.first)] = p.second;   // 1.62: + Cosmos (1.64: + extras)
    }
    // 1.48: every program plays its four macros (QUICK is a complete hub). A program that sets no
    // macro route gets the standard set, read from its own values; the macros start at 0, where a
    // route changes nothing (1.38: Macro 0 = no route, bit for bit). Only stages the program
    // already runs are routed (a route to a stage that is off would open it and cost CPU).
    {
        bool any = false;
        for (int k = 0; k < 24; k += 2) any = any || late[(size_t)(kMac1DstA + k - kLateFirst)] != 0.0f;
        if (!any)
        {
            auto L = [&](int i) -> float& { return late[(size_t)(i - kLateFirst)]; };
            auto route = [&](int m, int r, int dst, float amt)
            { L(kMac1DstA + 6 * m + 2 * r) = (float)dst; L(kMac1DstA + 6 * m + 2 * r + 1) = amt; };
            // Macro 1 Tone: a dark program opens (Bright), a bright one closes (Dark).
            if (v[(size_t)kCutoff] > 4000.0f) route(0, 0, Move::kCutoff, -50.0f);
            else { route(0, 0, Move::kCutoff, 50.0f); route(0, 1, Move::kReso, 20.0f); }
            // Macro 2 Shine: more shimmer and a little more reverb.
            route(1, 0, Move::kShimmer, 60.0f); route(1, 1, Move::kRevSend, 25.0f);
            // Macro 3: towards oscillator 2 when it adds a different colour (Layer), else wider.
            const bool osc2Own = v[(size_t)kOsc2Level] >= 15.0f
                && (v[(size_t)kOsc2Wave] != v[(size_t)kOsc1Wave] || v[(size_t)kOsc2Oct] != 0.0f || v[(size_t)kOsc2Semi] != 0.0f);
            if (osc2Own) { route(2, 0, Move::kLayer, 40.0f); route(2, 1, Move::kDetune, 30.0f); }
            else { route(2, 0, Move::kWidth, 60.0f); route(2, 1, Move::kDetune, 40.0f); }
            // Macro 4: the program's own stage, else Echo (more delay feedback) or Reverb.
            if (wat[0] >= 0.5f) route(3, 0, Move::kWaterLvl, 100.0f);
            else if (tex[0] > 0.0f) { route(3, 0, Move::kTexScan, 60.0f); route(3, 1, Move::kTexMix, 30.0f); }
            else if (grn[0] > 0.0f) { route(3, 0, Move::kGrainDens, 50.0f); route(3, 1, Move::kGrainSpray, 40.0f); }
            else if (str[0] > 0.0f) { route(3, 0, Move::kStrBright, 50.0f); route(3, 1, Move::kStrDecay, 40.0f); }
            else if (L(kPulseAmt) > 0.0f) route(3, 0, Move::kPulse, 40.0f);
            else if (L(kStrumAmt) > 0.0f) route(3, 0, Move::kStrum, 40.0f);
            else if (col[(size_t)(kFmtMix - kVowel)] > 0.0f)   // towards the far end of the vowels
                route(3, 0, Move::kVowel, col[0] >= 50.0f ? -35.0f : 35.0f);
            else if (col[(size_t)(kResoMix - kVowel)] > 0.0f) route(3, 0, Move::kResoMix, 40.0f);
            else if (v[(size_t)kDlyMix] >= 8.0f) { route(3, 0, Move::kDlyFb, 60.0f); route(3, 1, Move::kRevSend, 20.0f); }
            else { route(3, 0, Move::kRevSend, 60.0f); route(3, 1, Move::kWidth, 30.0f); }
        }
    }
    // 1.57 XY pad: every program decides what the pad moves, with two routes in its last two free mod
    // slots (from slot 8 down; a program with fewer free slots gets fewer). X: the program's Black Hole
    // (Macro 1 -> Horizon: the same amount, BHL), else its brightness (Cutoff +40 %, -40 % for a bright
    // program, like the standard Macro 1); Y: space (Rev Send +50 %). At rest (0 %) a route adds exactly 0,
    // and none of these destinations opens a stage: the program sounds as in 1.56 bit for bit.
    {
        int fs[4] = {-1, -1, -1, -1}, nf = 0;   // 1.68: up to four (DST: X plays three swell routes)
        for (int m = Move::kSlots - 1; m >= 0 && nf < 4; --m)
            if (v[(size_t)(kM1Src + 3 * m)] == 0.0f && v[(size_t)(kM1Src + 3 * m + 1)] == 0.0f && v[(size_t)(kM1Src + 3 * m + 2)] == 0.0f)
                fs[nf++] = m;
        auto slot = [&](int m, int src, int dst, float amt)
        {
            if (m < 0) return;
            v[(size_t)(kM1Src + 3 * m)] = (float)src; v[(size_t)(kM1Src + 3 * m + 1)] = (float)dst;
            v[(size_t)(kM1Src + 3 * m + 2)] = amt;
        };
        const float m1Dst = late[(size_t)(kMac1DstA - kLateFirst)], m1Amt = late[(size_t)(kMac1DstA + 1 - kLateFirst)];
        // 1.63 XY per family: the pad plays what the family is about (a table by name prefix), always
        // a stage the program already runs (else the 1.57 pair below). At rest the routes add exactly 0.
        int xd = 0, yd = Move::kRevSend;
        float xa = 0.0f, ya = 50.0f;
        {
            const std::string nm(name);
            const std::string fam = nm.substr(0, nm.find(' '));
            const float pulse = late[(size_t)(kPulseAmt - kLateFirst)], strum = late[(size_t)(kStrumAmt - kLateFirst)];
            const float fmt = col[(size_t)(kFmtMix - kVowel)], rso = col[(size_t)(kResoMix - kVowel)];
            const bool water = wat[0] >= 0.5f, grain = grn[0] > 0.0f, texOn = tex[0] > 0.0f, strings = str[0] > 0.0f;
            const bool cosOn = rhy[(size_t)tailIdx(kCosmosOn)] >= 0.5f;   // 1.69
            auto own = [&]()   // TOUR (and the stage rule): the program's own stage, like Macro 4
            {
                if (water) { xd = Move::kWaterLvl; xa = 60.0f; }
                else if (texOn) { xd = Move::kTexScan; xa = 60.0f; }
                else if (grain) { xd = Move::kGrainDens; xa = 50.0f; yd = Move::kGrainSpray; ya = 50.0f; }
                else if (strings) { xd = Move::kStrBright; xa = 50.0f; yd = Move::kStrDecay; ya = 40.0f; }
                else if (pulse > 0.0f) { xd = Move::kPulse; xa = 40.0f; }
                else if (strum > 0.0f) { xd = Move::kStrum; xa = 40.0f; }
                else if (cosOn) { xd = Move::kCosToneD; xa = 60.0f; }   // 1.69: TOUR Cosmos Radio: the sky brightens
            };
            if (fam == "WTR" && water) { xd = Move::kWaterLvl; xa = 60.0f; }
            else if (fam == "GRN" && grain) { xd = Move::kGrainDens; xa = 50.0f; yd = Move::kGrainSpray; ya = 50.0f; }
            else if (fam == "TEX" && texOn) { xd = Move::kTexScan; xa = 60.0f; }
            else if (fam == "SYM" && strings) { xd = Move::kStrBright; xa = 50.0f; yd = Move::kStrDecay; ya = 40.0f; }
            else if (fam == "PLS" && pulse > 0.0f) { xd = Move::kPulse; xa = 40.0f; }
            else if (fam == "ARP" && strum > 0.0f) { xd = Move::kStrum; xa = 40.0f; }
            else if (fam == "SHM") { xd = Move::kShimmer; xa = 60.0f; }
            else if (fam == "COL" && fmt > 0.0f) { xd = Move::kVowel; xa = col[0] >= 50.0f ? -35.0f : 35.0f; }
            else if (fam == "COL" && rso > 0.0f) { xd = Move::kResoMix; xa = 40.0f; }
            else if (fam == "FLT") { yd = Move::kReso; ya = 30.0f; }
            else if (fam == "MOV") { yd = Move::kWidth; ya = 60.0f; }
            else if (fam == "TOUR") own();
            // 1.69 CSM: X plays the sky. More events: the chirps where they lead (the strongest Cosmos layer at 50 % or
            // more: Mag Chor +50 %), else the whistlers (Whistler +50 %: they come about twice as often or more; Whistler
            // Night, Pulsar Clock, CSM Init). Where a noise layer leads (hiss, static) X brightens the sky instead (Cos
            // Tone +60 %): on noise the tone is what the ear follows, and a level near its top has no room left. Y stays
            // space (Rev Send). Until 1.68 X was the drone's brightness (Cutoff), which the macros still play.
            else if (fam == "CSM" && cosOn)
            {
                static const int kLay[5] = {kWhistlers, kMagChorus, kPulsar, kCosHiss, kCosStatic};
                int lead = -1;
                float best = 0.0f;
                for (int l = 0; l < 5; ++l)
                {
                    const float x = rhy[(size_t)tailIdx(kLay[l])];
                    if (x >= 50.0f && x > best) { best = x; lead = l; }
                }
                if (lead == 1) { xd = Move::kChorusD; xa = 50.0f; }
                else if (lead >= 3) { xd = Move::kCosToneD; xa = 60.0f; }
                else { xd = Move::kWhisD; xa = 50.0f; }
            }
            // 1.68 DST: X = the swell (Amp Atk, FEnv Atk, Amp Rel longer, as Macro 1); 1.71: Y = space (Rev Send, as
            // Macro 2; until 1.70 the rain). The lowest of the four slots holds Amp Atk, so XY X's value text says "Swell".
            if (fam == "DST" && fs[3] >= 0)
            {
                slot(fs[3], Move::kSrcXyX, Move::kAmpAtk, m1Amt);   // 1.71: as Macro 1 (60 %; Polar Bells 100 %)
                slot(fs[2], Move::kSrcXyX, Move::kFenvAtkD, 60.0f);
                slot(fs[1], Move::kSrcXyX, Move::kAmpRel, 50.0f);
                slot(fs[0], Move::kSrcXyY, Move::kRevSend, 50.0f);
                fs[0] = fs[1] = -1;   // done: the generic pair below writes nothing
            }
            // 1.78 NOR: X = the swell, Macro 1's three routes exactly (Amp Atk, FEnv Atk, then Amp Rel, or Amp Sus on the
            // struck sounds), Y = the fall (Horizon, as Macro 4: the pitch sinks, the sound darkens).
            if (fam == "NOR" && fs[3] >= 0)
            {
                for (int r = 0; r < 3; ++r)
                    slot(fs[3 - r], Move::kSrcXyX, (int)late[(size_t)(kMac1DstA + 2 * r - kLateFirst)],
                         late[(size_t)(kMac1DstA + 2 * r + 1 - kLateFirst)]);
                // The sinking pads (Horizon above 0) fall by themselves: there Y is space (Rev Send, as DST).
                const bool sinks = late[(size_t)(kHorizon - kLateFirst)] > 0.0f;
                slot(fs[0], Move::kSrcXyY, sinks ? Move::kRevSend : Move::kHorizon, 50.0f);
                fs[0] = fs[1] = -1;
            }
        }
        if ((int)m1Dst == Move::kHorizon && m1Amt != 0.0f) slot(fs[0], Move::kSrcXyX, Move::kHorizon, m1Amt);
        else if (xd != 0) slot(fs[0], Move::kSrcXyX, xd, xa);
        else slot(fs[0], Move::kSrcXyX, Move::kCutoff, v[(size_t)kCutoff] > 4000.0f ? -40.0f : 40.0f);
        slot(fs[1], Move::kSrcXyY, yd, ya);
    }
    // 1.48: staged; orderPrograms() adds them to the MPC's list in the family order.
    colProg_.push_back(col);
    grainProg_.push_back(grn);
    strProg_.push_back(str);
    texProg_.push_back(tex);
    waterProg_.push_back(wat);
    lateProg_.push_back(late);
    rhyProg_.push_back(rhy);
    progNames_.push_back(name);
    progVals_.push_back(v);
}

// ---- 1.11 MUTATE -------------------------------------------------------------------
// One press moves a musical subset of the sound towards a random point inside "safe" ranges.
// Mutate Amt = how far: each continuous parameter goes Amt of the way (in normalised units)
// from its current value to a random target in its safe range; a discrete one (wave, octave,
// chord, mod routing) changes with probability ~Amt to a value from its safe set. Amt 0 = no
// change. Kept: Master, HOLD / Hold Mode / Fade, envelopes, Unison / Voices / Quality (CPU),
// evolution, moods, movement switches, stars, Express routes, Rev Mode, Osc1 pitch and, unless
// Mutate Harm is on, Root / Scale / Tuning / Voicing / Chord Oct (and only open chords).
// 1.24: Lock Osc / Filter / FX / Mod keep a whole family (see the 1.24 note in Nebula.cpp).
// 1.36: + Texture (Osc family), Water and Mono Freq (FX), Pulse and Strum (Mod), each only while
// its module is on (Tex Mix / Pulse / Strum above 0, WATER / Mono Bass On); Colour was in Filter.
// 1.55: + Cross FM and the subharmonics (Osc), Flt Mode / filter 2 / Flt FM (Filter), Shim Blend /
// Shim Mode (FX), each only while in use, and the 1.35 envelope's curves, Decay and Sustain (Mod;
// Decay / Sustain only while Sustain < 100 %). Attack / Release times stay.
// Deterministic: every random number is a hash of (press counter, parameter, salt); the
// counter is saved in the project (extra state v12), so after a reload the same presses give
// the same parameters. Jumps glide like a program change (30 ms control glide, evolution
// glide offset, chord slot crossfades), so nothing clicks.
inline uint32_t Nebula::mutHash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}

inline float Nebula::mutRnd(uint32_t press, int what, int salt) const
{
    const uint32_t h = mutHash(press * 0x9E3779B9u ^ mutHash((uint32_t)what * 0x85EBCA6Bu + (uint32_t)salt * 0xC2B2AE35u + 0x6A09E667u));
    return (float)(h >> 8) * (1.0f / 16777216.0f);   // [0, 1)
}

// Continuous: Amt of the way to a random target in [lo, hi] (plain units, any mapping).
inline void Nebula::mutF(uint32_t n, float a, int i, float lo, float hi)
{
    const float nlo = param(i).toNormalised(lo), nhi = param(i).toNormalised(hi);
    const float target = nlo + mutRnd(n, i, 1) * (nhi - nlo);
    const float cur = getNormalised(i);
    setNormalised(i, cur + a * (target - cur));
}

// Discrete: with probability a * p, one value of the safe set.
inline void Nebula::mutC(uint32_t n, float a, float p, int i, std::initializer_list<int> set_)
{
    if (mutRnd(n, i, 2) >= a * p) return;
    const int k = std::min((int)set_.size() - 1, (int)(mutRnd(n, i, 3) * (float)set_.size()));
    set(i, (float)*(set_.begin() + k));
}

// Relative output peak of an oscillator shape position (wave + morph, 0..4; measured on Init
// through the filter: sine +0.8, triangle -0.8, saw 0, square +3.5 dB), as a gain.
inline float Nebula::shapeGain(float p)
{
    static const float t[9] = {0.8f, 0.1f, -0.8f, -0.6f, 0.0f, 2.3f, 3.5f, 2.1f, 0.8f};
    const float x = clamp(p, 0.0f, 4.0f) * 2.0f;
    const int i = std::min(7, (int)x);
    return dbToGain(t[i] + (x - (float)i) * (t[i + 1] - t[i]));
}

inline void Nebula::mutate()
{
    exOff();   // 1.76: an example on trial is not part of the sound that mutates
    // 1.23: the values before this press; the step is stored below if the press changed any.
    float before[kNumParams];
    for (int i = 0; i < kNumParams; ++i) before[i] = getNormalised(i);
    const uint32_t n = mutCount_.load(std::memory_order_relaxed) + 1;
    mutCount_.store(n, std::memory_order_relaxed);
    const float full = clamp(get(kMutAmt) * 0.01f, 0.0f, 1.0f);
    // 1.64 Mut Dir: with a direction the random part goes half as far and the direction's own parameters
    // then lean that way (see the end of this block). Random (0) = the 1.63 press, bit for bit.
    const int dir = clamp(getInt(kMutDir), 0, 5);
    const float a = dir != 0 ? 0.5f * full : full;
    float prev[kNumParams];
    if (dir != 0) for (int i = 0; i < kNumParams; ++i) prev[i] = get(i);
    const bool harm = getBool(kMutHarm);
    // 1.24 locks: a family that is locked is skipped (the others get the same values as unlocked).
    const bool lkOsc = getBool(kLockOsc), lkFlt = getBool(kLockFlt), lkFx = getBool(kLockFx), lkMod = getBool(kLockMod);
    if (a > 0.0f)
    {
      if (!lkOsc)
      {
        // Oscillators (Osc1 pitch kept: the drone stays in its register). The level is mutated
        // as an "effective" level (level x shape gain), so a new wave keeps the loudness in range.
        const float e1 = get(kOsc1Level) * shapeGain((float)getInt(kOsc1Wave) + get(kOsc1Morph) * 0.01f);
        const float e2 = get(kOsc2Level) * shapeGain((float)getInt(kOsc2Wave) + get(kOsc2Morph) * 0.01f);
        mutC(n, a, 0.5f, kOsc1Wave, {0, 1, 2, 3});
        mutC(n, a, 0.5f, kOsc2Wave, {0, 1, 2, 3});
        mutF(n, a, kOsc1Morph, 0.0f, 100.0f);
        mutF(n, a, kOsc2Morph, 0.0f, 100.0f);
        const float t1 = 50.0f + 20.0f * mutRnd(n, kOsc1Level, 1), t2 = 20.0f + 25.0f * mutRnd(n, kOsc2Level, 1);
        set(kOsc1Level, clamp((e1 + a * (t1 - e1)) / shapeGain((float)getInt(kOsc1Wave) + get(kOsc1Morph) * 0.01f), 20.0f, 100.0f));
        set(kOsc2Level, clamp((e2 + a * (t2 - e2)) / shapeGain((float)getInt(kOsc2Wave) + get(kOsc2Morph) * 0.01f), 0.0f, 100.0f));
        mutC(n, a, 0.5f, kOsc2Oct, {-1, 0, 1});
        mutC(n, a, 0.5f, kOsc2Semi, {0, 7, -5, 12});
        // Osc2 Fine: +-3..8 ct, never ~0 (an osc2 locked in phase with another note would give a
        // static, random peak level instead of a gentle beat).
        mutF(n, a, kOsc2Fine, mutRnd(n, kOsc2Fine, 4) < 0.5f ? -8.0f : 3.0f, mutRnd(n, kOsc2Fine, 4) < 0.5f ? -3.0f : 8.0f);
        mutF(n, a, kDetune, 4.0f, 20.0f);
        mutF(n, a, kSpread, 50.0f, 95.0f);
        mutF(n, a, kSubLevel, 0.0f, 25.0f);
        mutF(n, a, kNoiseLevel, 0.0f, 14.0f);
        mutF(n, a, kNoiseTone, 1000.0f, 6000.0f);
        // Drone Voices: open chords only, unless Mutate Harm (then any chord + the harmony).
        if (harm) mutC(n, a, 0.5f, kDroneVox, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
        else mutC(n, a, 0.5f, kDroneVox, {0, 1, 2, 3, 4, 5, 6});
        mutF(n, a, kChordLvl, 20.0f, 30.0f);
        // 1.36 Texture (only while it plays: MUTATE never switches a module on or off).
        if (get(kTexMix) > 0.0f)
        {
            mutF(n, a, kTexMix, 20.0f, 60.0f);
            mutF(n, a, kTexScan, 5.0f, 50.0f);
            mutF(n, a, kTexPos, 0.0f, 100.0f);
            mutF(n, a, kTexTone, 35.0f, 65.0f);
        }
        // 1.55 Cross FM and the subharmonics (only while they play). Sub Div among /2 /3 /4 /6 /8.
        if (get(kXfmAmt) > 0.0f)
        {
            mutF(n, a, kXfmAmt, 15.0f, 60.0f);
            mutF(n, a, kXfmTone, 30.0f, 80.0f);
            mutC(n, a, 0.3f, kXfmMode, {0, 1, 2});
        }
        if (get(kSubh1Lvl) > 0.0f) { mutF(n, a, kSubh1Lvl, 25.0f, 70.0f); mutC(n, a, 0.3f, kSubh1Div, {0, 1, 2, 4, 6}); }
        if (get(kSubh2Lvl) > 0.0f) { mutF(n, a, kSubh2Lvl, 25.0f, 70.0f); mutC(n, a, 0.3f, kSubh2Div, {0, 1, 2, 4, 6}); }
      }
      if (!lkFlt)
      {
        mutF(n, a, kAir, 20.0f, 60.0f);
        // Filter.
        mutF(n, a, kCutoff, 900.0f, 4500.0f);
        mutF(n, a, kReso, 0.0f, 30.0f);
        mutF(n, a, kLfoRate, 0.02f, 0.3f);
        mutF(n, a, kLfoDepth, 10.0f, 45.0f);
        // Colour.
        mutF(n, a, kVowel, 0.0f, 100.0f);
        mutF(n, a, kVowelMove, 0.0f, 60.0f);
        mutF(n, a, kFmtShift, -3.0f, 3.0f);
        mutF(n, a, kFmtMix, 0.0f, 35.0f);
        mutF(n, a, kResoMix, 0.0f, 20.0f);
        mutF(n, a, kResoDecay, 1.0f, 6.0f);
        mutF(n, a, kResoBright, 20.0f, 80.0f);
        // 1.55 multimode filter: Flt Mode among BP / HP / Notch only when it is one of them (LP and
        // Comb stay), filter 2 only while it is on, Flt FM only while it is above 0.
        {
            const int fm1 = getInt(kFltMode);
            if (fm1 >= 1 && fm1 <= 3) mutC(n, a, 0.3f, kFltMode, {1, 2, 3});
        }
        if (getInt(kFlt2Mode) != 0)
        {
            mutC(n, a, 0.3f, kFlt2Mode, {1, 2, 3, 4});
            mutF(n, a, kFlt2Oct, -2.0f, 2.0f);
            mutF(n, a, kFlt2Reso, 0.0f, 50.0f);
            mutC(n, a, 0.3f, kFltRoute, {0, 1});
        }
        if (get(kFltFm) > 0.0f) mutF(n, a, kFltFm, 10.0f, 60.0f);
      }
      if (!lkFx)
      {
        // FX amounts (Rev Mode kept: CPU).
        mutF(n, a, kDrive, 5.0f, 25.0f);
        mutF(n, a, kEnsMix, 20.0f, 50.0f);
        mutF(n, a, kEnsDepth, 30.0f, 70.0f);
        mutF(n, a, kDlyFb, 25.0f, 50.0f);
        mutF(n, a, kDlyTone, 2000.0f, 6000.0f);
        mutF(n, a, kDlyMix, 10.0f, 22.0f);
        mutF(n, a, kRevSize, 60.0f, 85.0f);
        mutF(n, a, kRevDamp, 20.0f, 70.0f);
        mutF(n, a, kBloom, 35.0f, 65.0f);
        mutF(n, a, kShimmer, 5.0f, 30.0f);
        mutF(n, a, kRevMix, 40.0f, 50.0f);
        // 1.36 Water and Mono Bass (only while they are on).
        if (getBool(kWaterOn))
        {
            mutF(n, a, kDropDens, 15.0f, 60.0f);
            mutF(n, a, kSceneAmt, 30.0f, 70.0f);
            mutF(n, a, kWaterDepth, 0.0f, 40.0f);
            mutF(n, a, kWaterWidth, 50.0f, 90.0f);
            mutC(n, a, 0.4f, kDropNotes, {1, 2});
        }
        // 1.67 City (only while it is on; the scene and Event Mix are the player's choice: kept).
        if (getBool(kCityOn))
        {
            mutF(n, a, kCityTone, 30.0f, 70.0f);
            if (get(kEvtRate) > 0.0f) mutF(n, a, kEvtRate, 10.0f, 60.0f);   // never switches the events on
            mutF(n, a, kCityDist, 20.0f, 80.0f);
            mutF(n, a, kCityWidth, 50.0f, 90.0f);
        }
        if (getBool(kMonoBass)) mutF(n, a, kMonoFreq, 80.0f, 200.0f);
        // 1.55 shimmer extensions, only while in use (Blend above 0, Mode not Normal: never switched on).
        if (get(kShimBlend) > 0.0f) mutF(n, a, kShimBlend, 15.0f, 50.0f);
        if (getInt(kShimMode) != 0) mutC(n, a, 0.3f, kShimMode, {1, 2, 3});
      }
        if (harm)
        {
            mutC(n, a, 0.5f, kRoot, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
            mutC(n, a, 0.5f, kScale, {0, 1, 2, 3, 4, 5});
            mutC(n, a, 0.3f, kTuning, {0, 1});          // Cosmic moves the tonic: never
            mutC(n, a, 0.5f, kVoicing, {0, 1, 2});
            mutC(n, a, 0.3f, kChordOct, {-1, 0, 1});
            mutF(n, a, kHarmDrift, 0.0f, 35.0f);
        }
      if (!lkMod)
      {
        // LFO rates (and gentle shapes) of the mod matrix.
        for (int l = 0; l < Move::kLfos; ++l)
        {
            mutF(n, a, kLfo1Rate + 2 * l, 0.005f, 0.3f);
            mutC(n, a, 0.3f, kLfo1Shape + 2 * l, {0, 1, 5});
        }
        // Mod slots: active ones change depth (and maybe destination) or switch off; empty
        // ones may get a gentle route while fewer than 3 are active (stacked routes would
        // swing the level too much). Only level-neutral destinations (Detune, Cutoff,
        // Layer, Shimmer): never Pitch, Reso, Pan, Width, Rev Send or Dly Fdbk.
        // 1.57: a route from the XY pad (XY X / XY Y) is the player's: MUTATE neither counts nor changes it,
        // and never gives its slot a new route.
        auto xySlot = [&](int m) { const int s = getInt(kM1Src + 3 * m); return s == Move::kSrcXyX || s == Move::kSrcXyY; };
        int routed = 0;
        for (int m = 0; m < Move::kSlots; ++m)
            if (getInt(kM1Src + 3 * m) != 0 && getInt(kM1Dst + 3 * m) != Move::kOff && !xySlot(m)) ++routed;
        for (int m = 0; m < Move::kSlots; ++m)
        {
            const int src = kM1Src + 3 * m, dst = src + 1, amt = src + 2;
            if (xySlot(m)) continue;
            const bool active = getInt(src) != 0 && getInt(dst) != Move::kOff;
            // 1.53: a route to Horizon is a performance gesture (the Black Hole): MUTATE leaves it alone.
            if (active && getInt(dst) == Move::kHorizon) continue;
            if (active)
            {
                if (mutRnd(n, src, 4) < a * 0.25f) { set(amt, 0.0f); set(src, 0.0f); set(dst, 0.0f); --routed; continue; }
                if (getInt(dst) == Move::kPitch) continue;   // a program's vibrato stays as it is
                mutC(n, a, 0.4f, dst, {Move::kDetune, Move::kCutoff, Move::kLayer, Move::kShimmer});
                mutF(n, a, amt, -25.0f, 25.0f);
            }
            else if (routed < 3 && mutRnd(n, src, 5) < a * 0.3f)
            {
                const int s = 1 + std::min(6, (int)(mutRnd(n, src, 6) * 7.0f));
                static const int dsts[4] = {Move::kDetune, Move::kCutoff, Move::kLayer, Move::kShimmer};
                const int d = dsts[std::min(3, (int)(mutRnd(n, dst, 6) * 4.0f))];
                const float r = mutRnd(n, amt, 6);
                const float depth = (10.0f + 15.0f * r) * (mutRnd(n, amt, 7) < 0.5f ? -1.0f : 1.0f);
                set(amt, 0.0f);            // route first at depth 0, then the depth: no jump
                set(src, (float)s); set(dst, (float)d);
                set(amt, depth * a);
                ++routed;
            }
        }
        // 1.36 Pulse and Strum (only while they play): rhythm, shape and ring, not the tempo grid's
        // Poly ratios.
        if (get(kPulseAmt) > 0.0f)
        {
            mutF(n, a, kPulseAmt, 30.0f, 80.0f);
            mutC(n, a, 0.4f, kPulseShape, {0, 1, 2, 3});
            mutF(n, a, kPulseWidth, 30.0f, 70.0f);
        }
        if (get(kStrumAmt) > 0.0f)
        {
            mutF(n, a, kStrumAmt, 50.0f, 100.0f);
            mutC(n, a, 0.4f, kStrumMode, {0, 1, 2, 3});
            mutF(n, a, kStrumRing, 100.0f, 400.0f);
        }
        // 1.55 the 1.35 envelope's shape (Attack / Release times stay: the program's playing feel):
        // both curves, and Decay / Sustain only while Sustain is under 100 % (else the decay is silent).
        mutF(n, a, kAtkCurve, -20.0f, 60.0f);
        mutF(n, a, kRelCurve, -20.0f, 60.0f);
        if (get(kAmpSus) < 100.0f)
        {
            mutF(n, a, kAmpSus, 40.0f, 90.0f);
            mutF(n, a, kAmpDecay, 800.0f, 6000.0f);
        }
      }
      if (dir != 0) mutLean(n, full, dir, prev);
    }
    // 1.23 history: a press that changed something becomes the newest step; the redo steps after
    // the current position are dropped; a full history forgets its oldest step.
    bool changed = false;
    for (int i = 0; i < kNumParams && !changed; ++i)
        changed = i != kMutate && i != kMutBack && i != kMutFwd && getNormalised(i) != before[i];
    if (changed)
    {
        if (histPos_ == kHist)
        {
            for (int k = 1; k < kHist; ++k) hist_[k - 1] = hist_[k];
            histPos_ = kHist - 1;
        }
        MutStep& e = hist_[histPos_];
        for (int i = 0; i < kNumParams; ++i) { e.before[i] = before[i]; e.after[i] = getNormalised(i); }
        histN_ = ++histPos_;
        histPublish();
    }
    requestDisplayUpdate();   // documented: the host re-reads names / values (once per press)
}

// ---- 1.64 Mut Dir -----------------------------------------------------------------------
// The direction's parameters move from where they were before this press (prev, plain values) towards the
// direction's end of their range, 50..100 % of Mutate Amt of the way (log parameters in log steps): every
// press goes that way, a few presses arrive. Locks hold their families; a module's parameters move only while
// it plays (MUTATE never switches a module on). Darker / Brighter: filter, air, resonator, delay and noise
// tone, damping, shimmer (and Texture / Strings / Cosmos tone). Wider: spread, detune, ensemble, room size and
// mix (and the layers' widths). Calmer / Livelier: the filter LFO, vowel motion, feedback, drive, the
// matrix LFO rates, Evo Speed and Movement (and Pulse, drop density, star density).
inline void Nebula::mutLean(uint32_t n, float full, int dir, const float* prev)
{
    const bool lkOsc = getBool(kLockOsc), lkFlt = getBool(kLockFlt), lkFx = getBool(kLockFx), lkMod = getBool(kLockMod);
    auto lean = [&](int i, float target)
    {
        const mpc::Param& P = param(i);
        const float t = clamp(target, P.min, P.max), x = prev[i];
        const float f = full * (0.5f + 0.5f * mutRnd(n, i, 9));
        float v = x + f * (t - x);
        if (P.logarithmic && x > 0.0f && t > 0.0f) v = x * std::pow(t / x, f);
        set(i, clamp(v, P.min, P.max));
    };
    const bool tex = get(kTexMix) > 0.0f, str = get(kStrMix) > 0.0f, cosm = getBool(kCosmosOn);
    const bool wat = getBool(kWaterOn), stars = getBool(kStarOn), city = getBool(kCityOn);   // 1.67: + City
    if (dir == 1 || dir == 2)   // Darker / Brighter
    {
        const bool up = dir == 2;
        if (!lkFlt)
        {
            lean(kCutoff, up ? 9000.0f : 500.0f);
            lean(kAir, up ? 80.0f : 0.0f);
            if (get(kResoMix) > 0.0f) lean(kResoBright, up ? 95.0f : 10.0f);
        }
        if (!lkFx)
        {
            lean(kRevDamp, up ? 5.0f : 90.0f);
            lean(kDlyTone, up ? 9000.0f : 800.0f);
            lean(kShimmer, up ? 50.0f : 0.0f);
            if (str) lean(kStrBright, up ? 95.0f : 10.0f);
            if (cosm) lean(kCosTone, up ? 85.0f : 15.0f);
            if (city) { lean(kCityTone, up ? 85.0f : 15.0f); lean(kCityDist, up ? 10.0f : 85.0f); }   // 1.67: far = darker
        }
        if (!lkOsc)
        {
            lean(kNoiseTone, up ? 8000.0f : 400.0f);
            if (tex) lean(kTexTone, up ? 85.0f : 15.0f);
        }
    }
    else if (dir == 3)   // Wider
    {
        if (!lkOsc)
        {
            lean(kSpread, 100.0f);
            lean(kDetune, 25.0f);
            if (tex) lean(kTexWidth, 100.0f);
        }
        if (!lkFx)
        {
            lean(kEnsMix, 70.0f);
            lean(kEnsDepth, 85.0f);
            lean(kRevSize, 95.0f);
            lean(kRevMix, 60.0f);
            if (str) lean(kStrSpread, 100.0f);
            if (wat) lean(kWaterWidth, 100.0f);
            if (cosm) lean(kCosWidth, 100.0f);
            if (city) lean(kCityWidth, 100.0f);   // 1.67
            if (stars) lean(kStarWidth, 100.0f);
        }
    }
    else   // Calmer (4) / Livelier (5)
    {
        const bool up = dir == 5;
        if (!lkFlt)
        {
            lean(kLfoRate, up ? 0.6f : 0.01f);
            lean(kLfoDepth, up ? 60.0f : 0.0f);
            if (get(kFmtMix) > 0.0f) lean(kVowelMove, up ? 70.0f : 0.0f);
        }
        if (!lkFx)
        {
            lean(kDlyFb, up ? 60.0f : 10.0f);
            lean(kDrive, up ? 30.0f : 0.0f);
            if (wat) lean(kDropDens, up ? 70.0f : 5.0f);
            if (city && get(kEvtRate) > 0.0f) lean(kEvtRate, up ? 70.0f : 5.0f);   // 1.67
        }
        if (!lkMod)
        {
            for (int l = 0; l < Move::kLfos; ++l) lean(kLfo1Rate + 2 * l, up ? 0.5f : 0.005f);
            lean(kEvoSpeed, up ? 70.0f : 0.0f);
            lean(kMovement, up ? 70.0f : 5.0f);
            if (get(kPulseAmt) > 0.0f) lean(kPulseAmt, up ? 80.0f : 10.0f);
            if (stars) lean(kStarDens, up ? 70.0f : 10.0f);
        }
    }
}

// ---- 1.23 MUTATE history -------------------------------------------------------------
// Step k of the history: forward = set the parameters it changed to their values after it (redo),
// else back to their values before it (undo). Only the parameters that step changed are written,
// so later edits of other parameters stay. A mod route changes at depth 0 (depth first to 0, then
// source / destination, then the depth), like mutate() itself, so no route jumps in at full depth.
inline void Nebula::histApply(int step, bool forward)
{
    const MutStep& e = hist_[step];
    const float* from = forward ? e.before : e.after;
    const float* to = forward ? e.after : e.before;
    bool slotAmt[kNumParams] = {};
    for (int m = 0; m < Move::kSlots; ++m)
    {
        const int src = kM1Src + 3 * m, dst = src + 1, amt = src + 2;
        slotAmt[amt] = true;
        if (from[src] != to[src] || from[dst] != to[dst]) set(amt, 0.0f);
    }
    slotAmt[kMutate] = slotAmt[kMutBack] = slotAmt[kMutFwd] = true;   // buttons: never written here
    for (int i = kDuo; i < kNumParams; ++i) slotAmt[i] = true;        // 1.74: nor DUO
    slotAmt[kSndType] = slotAmt[kSndPage] = slotAmt[kSound] = true;   // 1.73: nor the SOUNDS page (a sound is a program change)
    for (int i = 0; i < kNumParams; ++i)
        if (!slotAmt[i] && from[i] != to[i]) setNormalised(i, to[i]);
    for (int m = 0; m < Move::kSlots; ++m)
    {
        const int src = kM1Src + 3 * m, dst = src + 1, amt = src + 2;
        if (from[amt] != to[amt] || from[src] != to[src] || from[dst] != to[dst]) setNormalised(amt, to[amt]);
    }
}

inline void Nebula::histClear()
{
    histN_ = histPos_ = 0;
    histPublish();
}

inline void Nebula::histPublish()
{
    histPosPend_.store(histPos_, std::memory_order_relaxed);
    histNPend_.store(histN_, std::memory_order_relaxed);
}

// The history belongs to the thread holding mutating_ (the press guard). Program changes, state
// loads and saves (UI / host thread, never the audio thread) wait for a press in progress.
inline bool Nebula::histLock()
{
    for (int tries = 0; tries < 1000000; ++tries)
        if (!mutating_.exchange(true, std::memory_order_acquire)) return true;
    return false;
}
