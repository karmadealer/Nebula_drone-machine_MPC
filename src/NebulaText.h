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
// Keep every text <= 14 characters (pad / segment value box).
#pragma once

#include "mpc_plugin.h"

#include <cmath>
#include <cstdio>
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
static const char* const kRevModeText[2] = {nullptr, "Lush: wide"};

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
    if (u == "s" || u == "dB") { out = p.display(plain) + " " + u; return true; }
    if (u == "/s") { out = p.display(plain) + "/s"; return true; }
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

} // namespace nebtext
