// VoiceLP: the low-pass of a voice (and the states of the multimode filter), with coefficients that are
// computed once per control tick and copied to every voice (VoiceEngine's voices, NebulaVoiceEngine.h).
#pragma once

#include "dsp/math.h"
#include "NebulaSimd.h"

#include <cmath>

// The voice low-pass. The same arithmetic as mpc::dsp::SVF (set(), processAll(), the
// low-pass output, drive 1: voices never set a drive), but the coefficients can be computed
// once and copied: every voice and both channels get the same cutoff and resonance at a control
// tick, so the tan() runs once per tick instead of twice per voice. Bit-identical to SVF.
struct VoiceLPCoeffs { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, g = 0.0f, k = 2.0f; };

class VoiceLP
{
public:
    void setSampleRate(double sr) { sr_ = (float)sr; nyq_ = 0.49f * sr_; }
    // = SVF::set() (k is not needed by the low-pass output).
    VoiceLPCoeffs coeffs(float cutoffHz, float resonance) const
    {
        cutoffHz = mpc::dsp::clamp(cutoffHz, 5.0f, nyq_);
        resonance = mpc::dsp::clamp(resonance, 0.0f, 1.0f);
        const float g = std::tan(mpc::dsp::kPi * cutoffHz / sr_);
        const float k = 2.0f - 1.98f * resonance;
        VoiceLPCoeffs c;
        c.a1 = 1.0f / (1.0f + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        c.g = g; c.k = k;   // for the other outputs and Flt FM (the low-pass ignores them)
        return c;
    }
    void set(const VoiceLPCoeffs& c) { c_ = c; }
    const VoiceLPCoeffs& get() const { return c_; }
    void reset() { ic1eq_ = ic2eq_ = 0.0f; }
    // The two integrator states (the side-by-side multimode run, Nebula::renderFilterExtSb).
    float s1() const { return ic1eq_; }
    float s2() const { return ic2eq_; }
    void setState(float a, float b) { ic1eq_ = a; ic2eq_ = b; }
    // Multimode: one step of the same SVF with the given coefficients (FM: per sample), band
    // (v1) and low (v2) out; high = x - k v1 - v2, notch = x - k v1, normalised band = k v1.
    void step(float x, float a1, float a2, float a3, float& v1, float& v2)
    {
        const float v3 = x - ic2eq_;
        v1 = a1 * ic1eq_ + a2 * v3;
        v2 = ic2eq_ + a2 * ic1eq_ + a3 * v3;
        ic1eq_ = 2.0f * v1 - ic1eq_;
        ic2eq_ = 2.0f * v2 - ic2eq_;
    }
    // = SVF::process(x, Lowpass).
    float process(float x)
    {
        const float v3 = x - ic2eq_;
        const float v1 = c_.a1 * ic1eq_ + c_.a2 * v3;
        const float v2 = ic2eq_ + c_.a2 * ic1eq_ + c_.a3 * v3;
        ic1eq_ = 2.0f * v1 - ic1eq_;
        ic2eq_ = 2.0f * v2 - ic2eq_;
        return v2;
    }

#if NEBULA_SIMD
    // m filters side by side, x[j] filtered in place over n
    // samples (= n calls of f[j]->process()). Four filters share one vector register (NEON on
    // arm64) and two registers run interleaved, so the core overlaps 8 recurrences
    // (one voice alone is a chain of dependent multiply-adds that waits on its own latency).
    // n <= kMaxRun. Two registers (8 filters = 4 voices) at a time: 2 x (3 coefficients + 2
    // states + 4 samples) + temporaries fit the 32 NEON registers (three would spill to the stack).
    static constexpr int kMaxRun = 32;
    static void run(VoiceLP* const* f, float* const* x, int m, int n)
    {
        int j = 0;
        for (; m - j > 4; j += 8) runG<2>(f + j, x + j, m - j < 8 ? m - j : 8, n);
        if (m - j > 0) runG<1>(f + j, x + j, m - j, n);
    }
#endif

private:
#if NEBULA_SIMD
    template <int G>
    static void runG(VoiceLP* const* f, float* const* x, int m, int n)
    {
        using nebula::F4; using nebula::f4load; using nebula::f4store; using nebula::f4transpose;
        constexpr int L = 4 * G;
        alignas(16) float a1[L], a2[L], a3[L], s1[L], s2[L];
        // Unused lanes: a filter with a2 = a3 = 0 on a silent pad (it stays silent: no branches).
        float pad[kMaxRun] = {};
        float* xs[L];
        for (int j = 0; j < L; ++j)
        {
            const bool on = j < m;
            a1[j] = on ? f[j]->c_.a1 : 1.0f; a2[j] = on ? f[j]->c_.a2 : 0.0f; a3[j] = on ? f[j]->c_.a3 : 0.0f;
            s1[j] = on ? f[j]->ic1eq_ : 0.0f; s2[j] = on ? f[j]->ic2eq_ : 0.0f;
            xs[j] = on ? x[j] : pad;
        }
        F4 c1[G], c2[G], c3[G], ic1[G], ic2[G];
        for (int g = 0; g < G; ++g)
        {
            c1[g] = f4load(a1 + 4 * g); c2[g] = f4load(a2 + 4 * g); c3[g] = f4load(a3 + 4 * g);
            ic1[g] = f4load(s1 + 4 * g); ic2[g] = f4load(s2 + 4 * g);
        }
        int i = 0;
        for (; i + 4 <= n; i += 4)
        {
            F4 v[G][4];
            for (int g = 0; g < G; ++g)
            {
                for (int k = 0; k < 4; ++k) v[g][k] = f4load(xs[4 * g + k] + i);
                f4transpose(v[g][0], v[g][1], v[g][2], v[g][3]);   // v[g][k] = sample i + k of the 4 filters
            }
            for (int k = 0; k < 4; ++k)
                for (int g = 0; g < G; ++g)
                {
                    const F4 v3 = v[g][k] - ic2[g];
                    const F4 v1 = c1[g] * ic1[g] + c2[g] * v3;
                    const F4 v2 = ic2[g] + c2[g] * ic1[g] + c3[g] * v3;
                    ic1[g] = 2.0f * v1 - ic1[g];
                    ic2[g] = 2.0f * v2 - ic2[g];
                    v[g][k] = v2;
                }
            for (int g = 0; g < G; ++g)
            {
                f4transpose(v[g][0], v[g][1], v[g][2], v[g][3]);
                for (int k = 0; k < 4; ++k) f4store(xs[4 * g + k] + i, v[g][k]);
            }
        }
        for (; i < n; ++i)
        {
            alignas(16) float in[L];
            for (int j = 0; j < L; ++j) in[j] = xs[j][i];
            for (int g = 0; g < G; ++g)
            {
                const F4 v3 = f4load(in + 4 * g) - ic2[g];
                const F4 v1 = c1[g] * ic1[g] + c2[g] * v3;
                const F4 v2 = ic2[g] + c2[g] * ic1[g] + c3[g] * v3;
                ic1[g] = 2.0f * v1 - ic1[g];
                ic2[g] = 2.0f * v2 - ic2[g];
                f4store(in + 4 * g, v2);
            }
            for (int j = 0; j < m; ++j) xs[j][i] = in[j];
        }
        for (int g = 0; g < G; ++g) { f4store(s1 + 4 * g, ic1[g]); f4store(s2 + 4 * g, ic2[g]); }
        for (int j = 0; j < m; ++j) { f[j]->ic1eq_ = s1[j]; f[j]->ic2eq_ = s2[j]; }
    }
#endif
    float sr_ = 44100.0f, nyq_ = 21609.0f;
    VoiceLPCoeffs c_;
    float ic1eq_ = 0.0f, ic2eq_ = 0.0f;
};
