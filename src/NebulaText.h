// Nebula / Nebula FX - value texts ("talking values", Nebula 1.21 / FX 1.8). Used by formatValue()
// only (UI thread, never process()): no effect on the sound.
//
// The MPC shows a parameter's display text without its unit label and has no tooltips, so:
//   * a few discrete parameters say what they do: "Choice: meaning" ("Latch: holds", "On: frozen").
//     The part before ':' is the old choice name: skin_build.py uses it for the segment captions
//     and to recognise an Off / On pair as a switch (pad);
//   * times, frequencies and levels carry their unit ("450 ms", "2.5 s", "2.2 kHz", "-6.0 dB").
//     Semitones / cents / % stay bare: Osc Semi has only 25 steps and would turn into a menu in
//     the skin generator (host_sim reads a list of non-numeric texts as choices).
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
    return false;
}

} // namespace nebtext
