// NebulaTexture.h - 1.20 Texture source (Phase 28): WAV textures played per voice as a slowly
// scanned, looped, pitch-tracked layer mixed with the oscillators.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// TextureBank (UI thread only: constructor / prepare()):
//   scan()  lists Content/Textures/*.wav (names sorted, case-insensitive; files starting with '.'
//           - e.g. macOS "._" copies - skipped); the first 8 are slots 1-8.
//   load()  decodes them (dsp/wav.h), keeps at most 20 s and 2 channels, resamples once to the
//           session rate (4-point Hermite; a 4-pole low-pass first when the file rate is higher),
//           bakes an equal-power loop crossfade (min(0.5 s, length / 4)), and stores 16-bit
//           samples + the gain that brings the loop to unit RMS (every texture plays at the same
//           loudness). A file that cannot be read / is too short / silent leaves its slot empty;
//           empty slots (and a project's missing file) play a built-in texture generated here
//           (6 s, partials on C2 + soft noise), so the plugin always has a sound.
//   Pitch: a texture is taken to be in C2 (MPC note names, MIDI 48, 130.81 Hz) unless its name
//           ends with a note, e.g. "Cello_A1.wav" (A1 = MIDI 45, MPC names: C3 = MIDI 60).
//
// TexturePlayer (audio thread, nothing allocated): per voice two read heads with smooth (smoothstep)
//   windows half a grain apart (sum = 1). Each head reads the texture at the voice's pitch (rate = voice Hz /
//   texture root Hz, folded by octaves into 1/8..4) for one grain (Tex Grain), then restarts at
//   Tex Pos + the scan position (advancing at Tex Scan^2 x real time, 0 = frozen) + a fixed
//   per-note offset (so voices never play the same spot) + a random jitter of +-1/4 grain.
//   The slot, the start and the gain are latched per grain, so a Texture / Tex Pos change crossfades
//   over half a grain (no click). Mono textures read the right channel 0.37 of the loop away
//   (decorrelated stereo); Tex Width scales the side signal. Tex Tone = tilt around 700 Hz.
//   The result replaces the oscillators by Tex Mix (equal power: osc x sqrt(1 - m) + texture x
//   sqrt(m)) BEFORE the voice
//   filter and amp envelope, so Cutoff / Attack / Release / Hold apply to it like to the
//   oscillators. Eco: linear interpolation, one read per head (mono textures in mono); Normal:
//   linear, stereo (one read at Tex Width 0); High: Hermite. Read positions are 32.32 fixed point.
//   Skipped entirely while Tex Mix is 0 and its ramp has ended (default): bit-exact 1.19.
#pragma once

#include "mpc_plugin.h"
#include "dsp/wav.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <dirent.h>
#endif

namespace nebula {

struct TexData
{
    std::vector<int16_t> ch[2];   // [0] = last loop sample, [1..len] = loop, [len+1..len+3] = first 3
    int len = 0;                  // loop length (samples at the session rate)
    int chans = 0;                // 1 or 2
    float gain = 0.0f;            // int16 -> unit RMS
    float invRootHz = 1.0f;       // 1 / pitch of the texture
    bool ok() const { return len > 0; }
    size_t bytes() const { return (ch[0].size() + ch[1].size()) * sizeof(int16_t); }
};

class TextureBank
{
public:
    static constexpr int kSlots = 8;
    static constexpr double kMaxSec = 20.0;
    static constexpr int kDefRoot = 48;   // C2 in MPC note names (MIDI 48, 130.81 Hz)

    std::string name[kSlots];    // file names ("" = no file in this slot)
    std::string label[kSlots];   // value texts (<= 8 chars)
    int root[kSlots] = {};
    int count = 0;               // files found (<= 8)

    // Constructor only: list the folder. Never touches the audio data.
    void scan(const std::string& folder)
    {
        folder_ = folder;
        std::vector<std::string> files = listWavs(folder);
        count = (int)std::min<size_t>(files.size(), (size_t)kSlots);
        for (int i = 0; i < kSlots; ++i)
        {
            name[i] = i < count ? files[(size_t)i] : std::string();
            root[i] = kDefRoot;
            label[i] = i < count ? makeLabel(name[i], root[i], i) : std::string("Empty");
        }
    }

    int find(const std::string& file) const
    {
        if (file.empty()) return -1;
        for (int i = 0; i < count; ++i) if (name[i] == file) return i;
        return -1;
    }

    // prepare() only: decode + resample when the rate changed (or the first time).
    void load(float sr)
    {
        if (sr == sr_ && fallback_.ok()) return;
        sr_ = sr;
        makeFallback(sr);
        for (int i = 0; i < kSlots; ++i)
        {
            data_[i] = TexData();
            loadedOk_[i] = false;
            if (i >= count) continue;
            dsp::WavData w;
            if (!dsp::loadWav(folder_ + "/" + name[i], w)) continue;
            loadedOk_[i] = build(w, sr, root[i], data_[i]);
        }
    }

    const TexData& slot(int i) const { return (i >= 0 && i < kSlots && data_[i].ok()) ? data_[i] : fallback_; }
    const TexData& fallback() const { return fallback_; }
    bool loaded(int i) const { return i >= 0 && i < kSlots && loadedOk_[i]; }
    size_t bytes() const
    {
        size_t b = fallback_.bytes();
        for (const auto& d : data_) b += d.bytes();
        return b;
    }

    // ---- helpers (static, used by the tests too) ----
    static std::vector<std::string> listWavs(const std::string& dir)
    {
        std::vector<std::string> all, out;
#if defined(_WIN32)
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((dir + "/*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) all.push_back(fd.cFileName); }
            while (FindNextFileA(h, &fd));
            FindClose(h);
        }
#else
        if (DIR* d = opendir(dir.c_str()))
        {
            while (dirent* e = readdir(d)) all.push_back(e->d_name);
            closedir(d);
        }
#endif
        for (const auto& f : all)
        {
            if (f.size() < 5 || f[0] == '.') continue;
            std::string ext = f.substr(f.size() - 4);
            for (char& c : ext) c = (char)std::tolower((unsigned char)c);
            if (ext == ".wav") out.push_back(f);
        }
        std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
            const size_t n = std::min(a.size(), b.size());
            for (size_t i = 0; i < n; ++i)
            {
                const int ca = std::tolower((unsigned char)a[i]), cb = std::tolower((unsigned char)b[i]);
                if (ca != cb) return ca < cb;
            }
            return a.size() < b.size();
        });
        return out;
    }

    // "Cello_A1.wav" -> root 45 (MPC names: C3 = 60), label "Cello"; "02 Glass.wav" -> "Glass".
    static std::string makeLabel(const std::string& file, int& rootOut, int index)
    {
        std::string b = file.substr(0, file.size() - 4);
        rootOut = kDefRoot;
        const size_t p = b.find_last_of(" _-");
        if (p != std::string::npos)
        {
            const int r = parseNote(b.substr(p + 1));
            if (r >= 0) { rootOut = r; b = b.substr(0, p); }
        }
        size_t s = 0;
        while (s < b.size() && std::isdigit((unsigned char)b[s])) ++s;
        if (s > 0) while (s < b.size() && (b[s] == ' ' || b[s] == '_' || b[s] == '-' || b[s] == '.')) ++s;
        std::string l = b.substr(s);
        while (!l.empty() && l.back() == ' ') l.pop_back();
        if (l.size() > 8) l.resize(8);
        if (l.empty()) { l = "Tex "; l += (char)('1' + index); }
        return l;
    }

    // "A1", "C#2", "Eb3" (octave 0..8, MPC names: C3 = MIDI 60) -> MIDI note, else -1.
    static int parseNote(const std::string& t)
    {
        if (t.size() < 2 || t.size() > 3) return -1;
        static const int pcs[7] = {9, 11, 0, 2, 4, 5, 7};   // A B C D E F G
        const char c = (char)std::toupper((unsigned char)t[0]);
        if (c < 'A' || c > 'G') return -1;
        int pc = pcs[c - 'A'];
        size_t i = 1;
        if (t.size() == 3)
        {
            if (t[1] == '#') pc += 1;
            else if (t[1] == 'b') pc -= 1;
            else return -1;
            i = 2;
        }
        if (!std::isdigit((unsigned char)t[i])) return -1;
        const int oct = t[i] - '0';
        if (oct > 8) return -1;
        const int n = 12 * (oct + 2) + pc;
        return n >= 0 && n <= 127 ? n : -1;
    }

    // Decoded file -> loop at the session rate. False (slot left empty) when unusable.
    static bool build(const dsp::WavData& w, float sr, int rootNote, TexData& d)
    {
        const int chans = std::min(2, w.numChannels());
        if (chans < 1 || w.sampleRate < 1000.0 || sr < 1000.0f) return false;
        const size_t frames = std::min(w.numFrames(), (size_t)(kMaxSec * w.sampleRate));
        if (frames < 2048) return false;
        const double ratio = w.sampleRate / (double)sr;
        const int outLen = (int)std::floor((double)(frames - 2) / ratio);
        if (outLen < 1024) return false;
        std::vector<float> tmp[2];
        for (int c = 0; c < chans; ++c)
        {
            std::vector<float> src(w.channels[(size_t)c].begin(), w.channels[(size_t)c].begin() + (long)frames);
            if (ratio > 1.0001) lowpass(src, 0.45 * sr / w.sampleRate);   // anti-alias before decimating
            tmp[c].resize((size_t)outLen);
            for (int k = 0; k < outLen; ++k)
            {
                const double x = (double)k * ratio;
                const long i = (long)x;
                const float f = (float)(x - (double)i);
                auto at = [&](long j) { return src[(size_t)std::max(0L, std::min((long)frames - 1, j))]; };
                tmp[c][(size_t)k] = hermite(at(i - 1), at(i), at(i + 1), at(i + 2), f);
            }
        }
        // Equal-power loop crossfade: the last X samples fade into the first X.
        const int X = std::max(1, std::min(outLen / 4, (int)(0.5f * sr)));
        const int L = outLen - X;
        std::vector<float> loop[2];
        double sum = 0.0; float peak = 0.0f;
        for (int c = 0; c < chans; ++c)
        {
            loop[c].resize((size_t)L);
            for (int i = 0; i < L; ++i)
            {
                float v = tmp[c][(size_t)i];
                if (i < X)
                {
                    const float a = 1.5707963f * ((float)i + 0.5f) / (float)X;
                    v = tmp[c][(size_t)i] * std::sin(a) + tmp[c][(size_t)(L + i)] * std::cos(a);
                }
                loop[c][(size_t)i] = v;
                sum += (double)v * v; peak = std::max(peak, std::fabs(v));
            }
        }
        const double rms = std::sqrt(sum / ((double)L * chans));
        if (!(rms > 1.0e-5) || !(peak > 0.0f) || !std::isfinite(rms)) return false;
        const float q = 32767.0f / peak;
        for (int c = 0; c < 2; ++c) d.ch[c].clear();
        for (int c = 0; c < chans; ++c)
        {
            std::vector<int16_t>& b = d.ch[c];
            b.resize((size_t)L + 4);
            for (int i = 0; i < L; ++i)
                b[(size_t)i + 1] = (int16_t)std::lrint(std::max(-32767.0f, std::min(32767.0f, loop[c][(size_t)i] * q)));
            b[0] = b[(size_t)L];
            for (int i = 0; i < 3; ++i) b[(size_t)L + 1 + (size_t)i] = b[(size_t)(1 + (i % L))];
        }
        d.len = L;
        d.chans = chans;
        d.gain = (float)(1.0 / (rms * (double)q));
        d.invRootHz = 1.0f / (440.0f * std::exp2(((float)rootNote - 69.0f) / 12.0f));
        return true;
    }

    static float hermite(float xm1, float x0, float x1, float x2, float t)
    {
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

private:
    // Two passes of a Butterworth biquad low-pass (4 poles) at fc (fraction of the rate).
    static void lowpass(std::vector<float>& x, double fc)
    {
        const double k = std::tan(3.14159265358979 * std::min(0.49, fc)), q = 0.70710678;
        const double n = 1.0 / (1.0 + k / q + k * k);
        const double b0 = k * k * n, b1 = 2.0 * b0, b2 = b0, a1 = 2.0 * (k * k - 1.0) * n, a2 = (1.0 - k / q + k * k) * n;
        for (int pass = 0; pass < 2; ++pass)
        {
            double z1 = 0.0, z2 = 0.0;
            for (float& s : x)
            {
                const double in = s, out = b0 * in + z1;
                z1 = b1 * in - a1 * out + z2;
                z2 = b2 * in - a2 * out;
                s = (float)out;
            }
        }
    }

    // Built-in texture (no file needed): 6 s mono, partials on C2 with slow independent swells +
    // soft band-limited noise. Deterministic.
    void makeFallback(float sr)
    {
        dsp::WavData w;
        w.sampleRate = sr;
        const int n = (int)(6.0f * sr);
        w.channels.assign(1, std::vector<float>((size_t)n));
        const double f0 = 440.0 * std::exp2((kDefRoot - 69) / 12.0);
        const double harm[6] = {1, 2, 3, 4, 5, 6}, amp[6] = {1.0, 0.55, 0.35, 0.25, 0.12, 0.08};
        const double rate[6] = {0.11, 0.17, 0.23, 0.13, 0.31, 0.19};
        uint32_t r = 0x6D2B79F5u;
        double lp = 0.0, lp2 = 0.0;
        const double a = 1.0 - std::exp(-2.0 * 3.14159265358979 * 1200.0 / sr);
        for (int i = 0; i < n; ++i)
        {
            const double t = (double)i / sr;
            double s = 0.0;
            for (int k = 0; k < 6; ++k)
                s += amp[k] * (0.65 + 0.35 * std::sin(6.2831853 * rate[k] * t + k)) * std::sin(6.2831853 * f0 * harm[k] * t + 0.7 * k);
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            const double wn = (double)(r >> 8) / 8388608.0 - 1.0;
            lp += a * (wn - lp); lp2 += a * (lp - lp2);
            w.channels[0][(size_t)i] = (float)(0.3 * s + 0.6 * lp2);
        }
        build(w, sr, kDefRoot, fallback_);
    }

    std::string folder_;
    TexData data_[kSlots];
    TexData fallback_;
    bool loadedOk_[kSlots] = {};
    float sr_ = 0.0f;
};

// One read head: a grain window over a stretch of the texture. Positions are 32.32 fixed point
// (exact, cheap on both ARM targets): integer sample index in the high word, fraction in the low.
struct TexHead
{
    uint64_t pos = 0;            // read position in the loop
    uint64_t offR = 0;           // mono texture: right channel read offset (0 = stereo file)
    uint64_t rate = 1ull << 32;  // read increment
    float ph = 0.0f;             // window phase 0..1
    float g = 0.0f;              // data gain (latched with the grain)
    const TexData* d = nullptr;  // nullptr = start a grain at the next sample
};

// Per-voice state (lives in Nebula::Voice).
struct TexVoice
{
    TexHead h[2];
    float lpL = 0.0f, lpR = 0.0f;    // Tex Tone one-poles
    float hz = 130.81f;              // pitch of the voice (control tick; 0 = Fixed)
    float voff = 0.0f;               // fixed per-note offset (fraction of the loop)
    uint32_t rng = 1;
    // New note (voice was silent). Uses its own generator: the voice's rng (drift) is untouched.
    void start(int note, uint32_t order)
    {
        h[0] = TexHead(); h[1] = TexHead();
        h[1].ph = 0.5f;
        lpL = lpR = 0.0f;
        const float g = (float)note * 0.61803398875f;
        voff = 0.2f * (g - std::floor(g));
        rng = (0x9E3779B9u * (uint32_t)(note + 1)) ^ (order * 0x85EBCA6Bu) ^ 0x27D4EB2Fu;
        if (rng == 0) rng = 1;
    }
    float rnd()   // 0..1
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (float)(rng >> 8) * (1.0f / 16777216.0f);
    }
};

class TexturePlayer
{
public:
    static constexpr int kChunk = 32;
    static constexpr float kGain = 0.42f;   // unit-RMS texture -> about the oscillators' level (Init)
    enum Pitch { kKeyDown = 0, kKey, kKeyUp, kFixed };

    // Targets (readParams, once per block).
    float mixT = 0.0f;        // 0..1
    int slotT = 0;            // 0..7
    int pitchT = kKey;
    float scanT = 0.2f;       // 0..1 (speed = scan^2 x real time)
    float posT = 0.0f;        // 0..1 of the loop
    float grainT = 300.0f;    // ms
    float toneT = 0.0f;       // -1..1
    float widthT = 0.6f;      // 0..1
    int quality = 1;          // 0 Eco, 1 Normal, 2 High
    int missingSlot = -1;     // the project's file is missing: this slot plays the built-in texture

    void prepare(float sr)
    {
        sr_ = sr;
        coef_ = 1.0f - std::exp(-(float)kChunk / (0.03f * sr));   // ~30 ms mix glide
        lpA_ = 1.0f - std::exp(-6.2831853f * 700.0f / sr);
    }
    void reset() { scan_ = 0.0; snap(); }
    void snap() { m0_ = m1_ = mixT; gains(); gains(); latch(); }   // no glide (open / hard reset)

    // Runs in a chunk (32-sample grid): mix ramp started or not finished.
    bool running() const { return m0_ > 0.0f || m1_ > 0.0f; }
    bool wants() const { return mixT > 0.0f || running(); }

    // Control tick (32 grid), only while wants(): mix ramp and per-chunk constants.
    void tick()
    {
        m0_ = m1_;
        m1_ += coef_ * (mixT - m1_);
        if (mixT <= 0.0f && m1_ < 1.0e-4f) m1_ = 0.0f;
        if (mixT >= 1.0f && m1_ > 0.9999f) m1_ = 1.0f;
        gains();
        latch();
    }

    // Pitch of the voice: key-tracked Hz (voice Hz incl. tuning / bend / wow), 0 = Fixed.
    float voiceHz(float keyHz) const
    {
        if (pitch_ == kFixed) return 0.0f;
        return pitch_ == kKeyDown ? keyHz * 0.5f : (pitch_ == kKeyUp ? keyHz * 2.0f : keyHz);
    }
    void setVoice(TexVoice& tv, float keyHz) const
    {
        tv.hz = voiceHz(keyHz);
        for (auto& h : tv.h) if (h.d) h.rate = rateOf(tv.hz, *h.d);
    }

    // Mixes the texture of one voice into its oscillator sum (equal power):
    // b = b x sqrt(1 - m) + texture x sqrt(m), gains ramped linearly over the 32-sample chunk.
    void render(TexVoice& tv, const TextureBank& bank, float* bl, float* br, int n, int phase)
    {
        float tl[kChunk], tr[kChunk];
        for (int i = 0; i < n; ++i) { tl[i] = 0.0f; tr[i] = 0.0f; }
        const bool cubic = quality == 2;
        const bool stereoRead = quality != 0 && width_ > 0.0f;
        for (auto& h : tv.h)
        {
            int i = 0;
            while (i < n)
            {
                if (!h.d) restart(h, tv, bank, i);
                const TexData& d = *h.d;
                const uint64_t len = (uint64_t)d.len << 32;
                const int16_t* c0 = d.ch[0].data() + 1;
                const int16_t* c1 = d.chans == 2 ? d.ch[1].data() + 1 : c0;
                const uint64_t offR = d.chans == 2 ? 0 : h.offR;
                const bool twoReads = d.chans == 2 || stereoRead;
                uint64_t pos = h.pos;
                const uint64_t rate = h.rate;
                float ph = h.ph;
                const float inc = inc_, g = h.g;
                // Samples until this grain ends (the window phase reaches 1).
                int end = n;
                {
                    const float left = (1.0f - ph) / inc;
                    if (left < (float)(n - i)) end = i + std::max(1, (int)std::ceil(left));
                }
                if (cubic) { if (twoReads) seg<true, true>(c0, c1, len, offR, pos, rate, ph, inc, g, tl, tr, i, end);
                             else seg<true, false>(c0, c1, len, offR, pos, rate, ph, inc, g, tl, tr, i, end); }
                else { if (twoReads) seg<false, true>(c0, c1, len, offR, pos, rate, ph, inc, g, tl, tr, i, end);
                       else seg<false, false>(c0, c1, len, offR, pos, rate, ph, inc, g, tl, tr, i, end); }
                i = end;
                h.pos = pos;
                h.ph = ph;
                if (ph >= 1.0f) { h.ph = ph - 1.0f; restart(h, tv, bank, i); }
            }
        }
        const float wd = width_, a = lpA_, gl = gl_, gh = gh_;
        const float o0 = go0_, od = (go1_ - go0_) / (float)kChunk, t0 = gt0_, td = (gt1_ - gt0_) / (float)kChunk;
        float lpL = tv.lpL, lpR = tv.lpR;
        for (int i = 0; i < n; ++i)
        {
            const float mid = 0.5f * (tl[i] + tr[i]), side = 0.5f * (tl[i] - tr[i]) * wd;
            const float L = mid + side, R = mid - side;
            lpL += a * (L - lpL); lpR += a * (R - lpR);
            const float oL = gl * lpL + gh * (L - lpL), oR = gl * lpR + gh * (R - lpR);
            const float t = (float)(phase + 1 + i);
            const float go = o0 + od * t, gt = (t0 + td * t) * kGain;
            bl[i] = bl[i] * go + oL * gt;
            br[i] = br[i] * go + oR * gt;
        }
        tv.lpL = lpL; tv.lpR = lpR;
    }

    // After every voice of a chunk piece: the scan moves on.
    void advance(int n) { scan_ += scanStep_ * (double)n; if (scan_ > 1.0e9) scan_ -= 1.0e9; }

    double scanPos() const { return scan_; }
    float mixNow() const { return m1_; }

private:
    void gains()
    {
        go0_ = go1_; gt0_ = gt1_;
        go1_ = m1_ >= 1.0f ? 0.0f : std::sqrt(1.0f - m1_);
        gt1_ = std::sqrt(m1_);
    }

    void latch()
    {
        slot_ = std::max(0, std::min(TextureBank::kSlots - 1, slotT));
        pitch_ = std::max(0, std::min(3, pitchT));
        const float s = std::max(0.0f, std::min(1.0f, scanT));
        scanStep_ = (double)(s * s);
        pos_ = std::max(0.0f, std::min(1.0f, posT));
        const float ms = std::max(20.0f, std::min(4000.0f, grainT));
        grainSmp_ = ms * 0.001f * sr_;
        inc_ = 1.0f / grainSmp_;
        const float t = std::max(-1.0f, std::min(1.0f, toneT));
        gl_ = 1.0f - 0.5f * std::max(t, 0.0f);
        gh_ = 1.0f + t;
        width_ = std::max(0.0f, std::min(1.0f, widthT));
    }

    static uint64_t rateOf(float hz, const TexData& d)
    {
        float r = 1.0f;
        if (hz > 0.0f)
        {
            r = hz * d.invRootHz;
            while (r > 4.0f) r *= 0.5f;
            while (r < 0.125f) r *= 2.0f;
        }
        return (uint64_t)((double)r * 4294967296.0 + 0.5);
    }

    // New grain for head h at sample i of the current piece.
    void restart(TexHead& h, TexVoice& tv, const TextureBank& bank, int i)
    {
        const TexData& d = (slot_ == missingSlot) ? bank.fallback() : bank.slot(slot_);
        const double L = (double)d.len;
        const double jit = ((double)tv.rnd() - 0.5) * 0.5 * (double)grainSmp_;
        double s = (double)pos_ * L + scan_ + scanStep_ * (double)i + (double)tv.voff * L + jit;
        s = std::fmod(s, L);
        if (s < 0.0) s += L;
        if (!(s >= 0.0 && s < L)) s = 0.0;
        uint64_t p = (uint64_t)(s * 4294967296.0);
        if (p >= ((uint64_t)d.len << 32)) p = 0;
        h.pos = p;
        h.offR = d.chans == 1 ? ((uint64_t)(0.37 * L) << 32) : 0;
        h.d = &d;
        h.g = d.gain;
        h.rate = rateOf(tv.hz, d);
    }

    // One head over samples [i, end) of a grain: smoothstep window (the two heads sum to 1) x the
    // texture read at pos (and pos + offR for a mono file's right channel).
    template <bool Cubic, bool Two>
    static void seg(const int16_t* c0, const int16_t* c1, uint64_t len, uint64_t offR, uint64_t& posIo, uint64_t rate,
                    float& phIo, float inc, float g, float* tl, float* tr, int i, int end)
    {
        uint64_t pos = posIo;
        float ph = phIo;
        for (; i < end; ++i)
        {
            const float x = 1.0f - std::fabs(2.0f * ph - 1.0f);
            const float w = x * x * (3.0f - 2.0f * x) * g;
            const float l = read(c0, pos, Cubic);
            float r = l;
            if (Two)
            {
                uint64_t pr = pos + offR;
                if (pr >= len) pr -= len;
                r = read(c1, pr, Cubic);
            }
            tl[i] += l * w; tr[i] += r * w;
            pos += rate;
            if (pos >= len) pos -= len;
            ph += inc;
        }
        posIo = pos; phIo = ph;
    }

    static float read(const int16_t* p0, uint64_t pos, bool cubic)
    {
        const uint32_t k = (uint32_t)(pos >> 32);
        const float f = (float)(uint32_t)pos * (1.0f / 4294967296.0f);
        const int16_t* p = p0 + k;
        if (!cubic) { const float a = (float)p[0]; return a + f * ((float)p[1] - a); }
        return TextureBank::hermite((float)p[-1], (float)p[0], (float)p[1], (float)p[2], f);
    }

    float sr_ = 44100.0f, coef_ = 0.1f, lpA_ = 0.1f;
    float m0_ = 0.0f, m1_ = 0.0f;
    float go0_ = 1.0f, go1_ = 1.0f, gt0_ = 0.0f, gt1_ = 0.0f;
    double scan_ = 0.0, scanStep_ = 0.0;
    int slot_ = 0, pitch_ = kKey;
    float pos_ = 0.0f, grainSmp_ = 13230.0f, inc_ = 1.0f / 13230.0f;
    float gl_ = 1.0f, gh_ = 1.0f, width_ = 0.6f;
};

} // namespace nebula
