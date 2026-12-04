// Nebula / Nebula FX - value texts ("talking values", Nebula 1.21 / FX 1.8). Used by formatValue()
// only (UI thread, never process()): no effect on the sound.
//
// The MPC shows a parameter's display text without its unit label and has no tooltips, so:
//   * a few discrete parameters say what they do: "Choice: meaning" ("Latch: holds", "On: frozen").
//     The part before ':' is the old choice name: skin_build.py uses it for the segment captions
//     and to recognise an Off / On pair as a switch (pad);
//   * times, frequencies and levels carry their unit ("450 ms", "2.5 s", "2.2 kHz", "-6.0 dB").
//     Integer semitones stay bare: Osc Semi has only 25 steps and would turn into a menu in
//     the skin generator (host_sim reads a list of 16 / 64 non-numeric texts as choices).
//   * 1.30 (FX 1.9): % and cents carry their unit too ("40 %", "+4 ct", bipolar ones signed:
//     "-35 %"), a level that switches a layer off reads "Off" at 0, pans read "L 40" / "C" /
//     "R 40", stereo widths "Mono" at 0. Only continuous parameters (>= 91 steps): host_sim
//     still sees them as continuous, so params.json and the skins keep their kinds (they move
//     from "int" to "float" in params.json, which nothing reads).
//   * 1.50 (FX 1.11): continuous parameters also say what their value does to the sound, a word
//     before the number ("Warm 2.2 kHz", "Hall 45 %", "Seasick 80 %"): tell() and the WORD tables
//     below. The number stays (a value text of only words would make host_sim see a menu, and
//     the number is the precise part); "Off" / "Mono" / named landmarks stay as they are. A word
//     covers a band of values: below[i] is the first value of the next band (same unit as the
//     parameter: %, Hz, ms, s). The whole text is at most kTellMax characters and kTellWidth wide
//     (the knob's value line, tellWidth()); a word that would not fit is left out.
// Keep every text <= 14 characters (pad / segment value box).
#pragma once

#include "mpc_plugin.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace nebtext {

// Discrete parameter: texts[i] for step i (nullptr = keep the plain choice name).
template <int N>
inline bool pick(const char* const (&texts)[N], float plain, std::string& out)
{
    const int i = (int)std::lround(plain);
    if (i < 0 || i >= N || !texts[i]) return false;
    out = texts[i];
    return true;
}

// Off / On switch.
inline bool onOff(float plain, const char* off, const char* on, std::string& out)
{
    out = plain >= 0.5f ? on : off;
    return true;
}

// Tempo sync switches (Off = the free rate / time knob, On = a division of the MPC tempo).
inline bool sync(float plain, std::string& out) { return onOff(plain, "Off: free", "On: tempo", out); }

// Shared texts (same meaning in Nebula and Nebula FX).
static const char* const kQualityText[3] = {"Eco: low CPU", nullptr, "High: best"};
static const char* const kFreezeModeText[2] = {"Classic: loop", "Spectral: still"};
static const char* const kRevModeText[3] = {nullptr, "Lush: wide", "Vast: endless"};   // 1.66: + Vast (Nebula only)

// Unit label appended to a numeric display text (ms -> s and Hz -> kHz from 1000 up).
inline bool withUnit(const mpc::Param& p, float plain, std::string& out)
{
    if (p.kind != mpc::Param::Kind::Float && p.kind != mpc::Param::Kind::Int) return false;
    const std::string& u = p.unit;
    char b[32];
    if (u == "ms" || u == "Hz")
    {
        if (std::fabs(plain) >= 999.5f)
        {
            const float v = plain / 1000.0f;
            const char* big = u == "ms" ? "s" : "kHz";
            std::snprintf(b, sizeof b, std::fabs(v) < 9.95f ? "%.1f %s" : "%.0f %s", (double)v, big);
            out = b;
        }
        else out = p.display(plain) + " " + u;
        return true;
    }
    if (u == "s" || u == "dB" || u == "min") { out = p.display(plain) + " " + u; return true; }   // 1.64: + min (Tide Time)
    if (u == "/s") { out = p.display(plain) + "/s"; return true; }
    if (u == "x") { out = p.display(plain) + " x"; return true; }   // 1.51.2: Chaos Rate (speed multiplier)
    // 1.30: %, cents and (fractional) semitones. Bipolar ranges get a sign ("+35 %", "-35 %").
    const bool bip = p.min < 0.0f;
    if (u == "%")
    {
        const int v = (int)std::lround(plain);
        std::snprintf(b, sizeof b, bip && v > 0 ? "+%d %%" : "%d %%", v);
        out = b;
        return true;
    }
    if ((u == "ct" || u == "st") && p.kind == mpc::Param::Kind::Float)
    {
        std::string d = p.display(plain);
        if (d == "-0" || d == "-0.0") d.erase(0, 1);
        if (bip && plain > 0.0f && d.find_first_not_of("0.") != std::string::npos) d = "+" + d;
        out = d + " " + u;
        return true;
    }
    return false;
}

// 1.30: a level / amount whose 0 switches its layer off reads "Off" there, "%" elsewhere.
inline bool offAtZero(const mpc::Param& p, float plain, std::string& out)
{
    if (std::lround(plain) == 0) { out = "Off"; return true; }
    return withUnit(p, plain, out);
}

// 1.30: a stereo width that is mono at 0.
inline bool monoAtZero(const mpc::Param& p, float plain, std::string& out)
{
    if (std::lround(plain) == 0) { out = "Mono"; return true; }
    return withUnit(p, plain, out);
}

// 1.30: pan -100..100 % -> "L 40", "C", "R 40".
inline bool pan(float plain, std::string& out)
{
    const int v = (int)std::lround(plain);
    if (v == 0) { out = "C"; return true; }
    out = (v < 0 ? "L " : "R ") + std::to_string(v < 0 ? -v : v);
    return true;
}

// 1.30: Randomness, 0 = a smooth periodic orbit, 100 = a smooth random path.
inline bool randomness(const mpc::Param& p, float plain, std::string& out)
{
    const int v = (int)std::lround(plain);
    if (v == 0) { out = "Periodic"; return true; }
    if (v == 100) { out = "Random"; return true; }
    return withUnit(p, plain, out);
}

// 1.30: oscillator morph from the base wave towards the next one (Sine > Triangle > Saw >
// Square > Sine): "Saw" at 0, "Saw>Sqr 40%" between, the next wave's name at 100.
inline bool oscMorph(int wave, float plain, std::string& out)
{
    static const char* const full[4] = {"Sine", "Triangle", "Saw", "Square"};
    static const char* const shrt[4] = {"Sine", "Tri", "Saw", "Sqr"};
    const int w = wave & 3, nx = (w + 1) & 3;
    const int v = (int)std::lround(plain);
    if (v <= 0) { out = full[w]; return true; }
    if (v >= 100) { out = full[nx]; return true; }
    char b[32];
    std::snprintf(b, sizeof b, "%s>%s %d%%", shrt[w], shrt[nx], v);
    out = b;
    return true;
}

// ---- 1.50 telling words -------------------------------------------------------------------
inline constexpr size_t kTellMax = 13;

// Rough width of a text in the knob's value font, in average characters: m / w / M / W are wide,
// i / l / t / 1 / '.' / ' ' narrow (Titillium Web; checked on the previews: 11.5 fits the value line).
inline constexpr float kTellWidth = 11.5f;
inline float tellWidth(const char* s)
{
    float w = 0.0f;
    for (; *s; ++s)
    {
        const char c = *s;
        w += (c == 'm' || c == 'w' || c == 'M' || c == 'W') ? 1.5f
           : (c == 'i' || c == 'l' || c == 't' || c == '1' || c == '.' || c == ' ' || c == 'I' || c == 'f' || c == 'r') ? 0.5f : 1.0f;
    }
    return w;
}

struct Word { float below; const char* word; };   // the word of the values < below (last: the rest)

// Puts the band's word before a numeric text ("2.2 kHz" -> "Warm 2.2 kHz"). Texts that are not a
// number ("Off", "Mono", "As set", a landmark name) stay as they are.
template <int N>
inline void tell(const Word (&w)[N], float plain, std::string& out)
{
    if (out.empty()) return;
    const unsigned char c0 = (unsigned char)out[0];
    const bool numeric = std::isdigit(c0) || ((c0 == '+' || c0 == '-') && out.size() > 1 && std::isdigit((unsigned char)out[1]));
    if (!numeric) return;
    const char* t = w[N - 1].word;
    for (int i = 0; i < N - 1; ++i)
        if (plain < w[i].below) { t = w[i].word; break; }
    if (!t || std::strlen(t) + 1 + out.size() > kTellMax || tellWidth(t) + 0.5f + tellWidth(out.c_str()) > kTellWidth) return;
    out.insert(0, 1, ' ');
    out.insert(0, t);
}

// Word tables shared by Nebula and Nebula FX (design/ui-phase1-map.md, "Telling values").
// Tone
inline constexpr Word kWCutoff[5]  = {{300.0f, "Dull"}, {900.0f, "Dark"}, {3000.0f, "Warm"}, {8000.0f, "Open"}, {0.0f, "Airy"}};   // Hz
inline constexpr Word kWReso[4]    = {{12.0f, "Smooth"}, {45.0f, "Peaky"}, {75.0f, "Ringing"}, {0.0f, "Whistle"}};
inline constexpr Word kWLowCut[4]  = {{35.0f, "Full"}, {70.0f, "Clean"}, {130.0f, "Lean"}, {0.0f, "Thin"}};                       // Hz
inline constexpr Word kWAir[4]     = {{15.0f, "Plain"}, {45.0f, "Silky"}, {75.0f, "Bright"}, {0.0f, "Airy"}};
inline constexpr Word kWBright[3]  = {{30.0f, "Dark"}, {70.0f, "Mellow"}, {0.0f, "Bright"}};
inline constexpr Word kWDrive[3]   = {{30.0f, "Warm"}, {65.0f, "Hot"}, {0.0f, "Crushed"}};
inline constexpr Word kWGrowl[3]   = {{25.0f, "Edge"}, {60.0f, "Growl"}, {0.0f, "Chaos"}};          // Cross FM, Flt FM
inline constexpr Word kWHarsh[3]   = {{35.0f, "Smooth"}, {70.0f, "Edgy"}, {0.0f, "Harsh"}};         // XFM Tone
inline constexpr Word kWNoise[4]   = {{10.0f, "Breath"}, {35.0f, "Hiss"}, {70.0f, "Rush"}, {0.0f, "Storm"}};
inline constexpr Word kWNoiseTone[4] = {{700.0f, "Deep"}, {2000.0f, "Soft"}, {5000.0f, "Hiss"}, {0.0f, "Fizz"}};               // Hz
// Width, detune, analog motion
inline constexpr Word kWDetune[4]  = {{4.0f, "Clean"}, {14.0f, "Lush"}, {28.0f, "Wide"}, {0.0f, "Swarm"}};                       // ct
inline constexpr Word kWWidth[3]   = {{35.0f, "Narrow"}, {75.0f, "Wide"}, {0.0f, "Huge"}};
inline constexpr Word kWDrift[4]   = {{15.0f, "Steady"}, {40.0f, "Analog"}, {70.0f, "Loose"}, {0.0f, "Seasick"}};
inline constexpr Word kWWow[4]     = {{20.0f, "Tape"}, {50.0f, "Warble"}, {80.0f, "Warped"}, {0.0f, "Seasick"}};
inline constexpr Word kWEns[3]     = {{30.0f, "Subtle"}, {70.0f, "Chorus"}, {0.0f, "Deep"}};
inline constexpr Word kWStrDetune[3] = {{20.0f, "Pure"}, {60.0f, "Beating"}, {0.0f, "Sour"}};
// Levels of a layer (how present it is in the mix)
inline constexpr Word kWMix[4]     = {{25.0f, "Touch"}, {60.0f, "Blend"}, {90.0f, "Rich"}, {0.0f, "Full"}};
// Space
inline constexpr Word kWRoom[4]    = {{25.0f, "Room"}, {55.0f, "Hall"}, {85.0f, "Church"}, {0.0f, "Cosmos"}};
inline constexpr Word kWDamp[3]    = {{25.0f, "Bright"}, {60.0f, "Warm"}, {0.0f, "Dark"}};
inline constexpr Word kWPreDly[4]  = {{12.0f, "Tight"}, {50.0f, "Close"}, {120.0f, "Apart"}, {0.0f, "Slap"}};                     // ms
inline constexpr Word kWBloom[3]   = {{25.0f, "Quick"}, {65.0f, "Soft"}, {0.0f, "Slow"}};
inline constexpr Word kWShimmer[3] = {{30.0f, "Glint"}, {65.0f, "Shine"}, {0.0f, "Halo"}};
inline constexpr Word kWDlyFb[4]   = {{20.0f, "Single"}, {50.0f, "Echoes"}, {80.0f, "Long"}, {0.0f, "Endless"}};
inline constexpr Word kWDlyTone[3] = {{1500.0f, "Dark"}, {5000.0f, "Tape"}, {0.0f, "Clear"}};                                    // Hz
inline constexpr Word kWDlyTime[4] = {{60.0f, "Double"}, {150.0f, "Slap"}, {600.0f, "Echo"}, {0.0f, "Long"}};                     // ms
// Time and motion
inline constexpr Word kWRateHz[5]  = {{1.0f / 60.0f, "Still"}, {0.1f, "Slow"}, {1.0f, "Wave"}, {5.0f, "Pulse"}, {0.0f, "Flutter"}};   // Hz
inline constexpr Word kWChaos[4]   = {{0.05f, "Still"}, {0.3f, "Slow"}, {1.5f, "Wave"}, {0.0f, "Fast"}};                          // x (1.51.2)
inline constexpr Word kWFollow[3]  = {{80.0f, "Fast"}, {600.0f, "Soft"}, {0.0f, "Slow"}};                                       // ms
inline constexpr Word kWGlide[3]   = {{100.0f, "Snap"}, {1000.0f, "Glide"}, {0.0f, "Melt"}};                                      // ms
inline constexpr Word kWAttack[4]  = {{30.0f, "Snap"}, {400.0f, "Soft"}, {3000.0f, "Slow"}, {0.0f, "Glacial"}};                   // ms
inline constexpr Word kWRelease[4] = {{200.0f, "Short"}, {2000.0f, "Tail"}, {8000.0f, "Long"}, {0.0f, "Endless"}};                // ms
inline constexpr Word kWDecay[3]   = {{300.0f, "Short"}, {3000.0f, "Medium"}, {0.0f, "Long"}};                                    // ms
inline constexpr Word kWRing[3]    = {{1.0f, "Short"}, {5.0f, "Ring"}, {0.0f, "Long"}};                                           // s
inline constexpr Word kWStrRing[3] = {{4.0f, "Short"}, {12.0f, "Ring"}, {0.0f, "Long"}};                                          // s
// Grains and density
inline constexpr Word kWGrainSize[3] = {{45.0f, "Dust"}, {150.0f, "Grains"}, {0.0f, "Smear"}};                                    // ms
inline constexpr Word kWGrainDens[3] = {{4.0f, "Sparse"}, {15.0f, "Rain"}, {0.0f, "Wash"}};                                       // per s
inline constexpr Word kWSpray[3]   = {{20.0f, "Tight"}, {60.0f, "Loose"}, {0.0f, "Wild"}};
inline constexpr Word kWDensity[3] = {{30.0f, "Sparse"}, {70.0f, "Rain"}, {0.0f, "Storm"}};

} // namespace nebtext
