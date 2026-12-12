// Nebula - LiveEngine's value texts (UI thread): scenes, Journey, mutes, Init Layer, Swell In, FADE OUT, Safety,
// Seamless, the set list, the sound playing. Included at the end of NebulaLive.h.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once

inline std::string LiveEngine::secsText(float s)
{
    char b[32];
    if (s < 9.95f) std::snprintf(b, sizeof b, "%.1f s", s);
    else if (s < 100.0f) std::snprintf(b, sizeof b, "%.0f s", s);
    else std::snprintf(b, sizeof b, "%d:%02d", (int)s / 60, (int)s % 60);
    return std::string(b);
}

inline std::string LiveEngine::clockText(int s)
{
    char b[32];
    std::snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
    return std::string(b);
}

// The scene, Journey and leg texts; the rest in outText().
template <class P> inline bool LiveEngine::text(P& p, int index, float plain, std::string& out)
{
    char b[32];
    const int iv = (int)std::lround(plain);
    switch (index)
    {
        case kScene:
        {
            if (iv < 1) { out = "None"; return true; }
            const int st = sceneSnap_.load(std::memory_order_relaxed);
            if (st >= 2000) { out = "Scene " + std::to_string(iv) + " bar"; return true; }
            if (st >= 1000) { out = "To " + std::to_string(iv) + " " + std::to_string(st - 1000) + "%"; return true; }
            out = "Scene " + std::to_string(iv);
            return true;
        }
        case kStore: out = plain >= 0.5f ? "On" : "Off"; return true;   // Off / On: a pad (the scene pads say "STORE + tap")
        case kSceneGlide: out = plain <= 0.0f ? "Jump" : secsText(plain); return true;
        case kJourney:
        {
            const int st = jState_.load(std::memory_order_relaxed);
            if (st == 2) { out = "Need 2 scenes"; return true; }
            if (plain < 0.5f) { out = st == 3 ? "Done" : "Off"; return true; }
            if (st != 1) { out = "On"; return true; }   // not started yet (the audio thread starts it)
            const int leg = jLeg_.load(std::memory_order_relaxed), s = jSecs_.load(std::memory_order_relaxed);
            if (leg >= 100) out = "To " + std::to_string(leg - 100 + 1) + " " + clockText(s);
            else out = std::to_string(leg / 10 + 1) + ">" + std::to_string(leg % 10 + 1) + " " + clockText(s);
            return true;
        }
        case kJrnyLoop: out = plain >= 0.5f ? "Loop" : "Once"; return true;
        case kLeg1Time: case kLeg2Time: case kLeg3Time: case kLeg4Time:
            std::snprintf(b, sizeof b, plain < 9.95f ? "%.1f min" : "%.0f min", plain); out = b; return true;
        default: return outText(p, index, plain, out);
    }
}

// The layer mutes, Init Layer, Swell In, FADE OUT, Safety, Seamless, the set list and the sound playing.
template <class P> inline bool LiveEngine::outText(P& p, int index, float plain, std::string& out)
{
    const int iv = (int)std::lround(plain);
    switch (index)
    {
        case kMuteWater: case kMuteStars: case kMuteGrain: case kMuteStr: case kMuteTex: case kMuteCosmos: case kMuteCity:
        {   // a pad: "Mute Water On"; while its fade runs, which way ("Fading" / "Back in")
            const int k = index == kMuteCosmos ? 5 : (index == kMuteCity ? 6 : index - kMuteWater);
            const bool fadingNow = (muteSnap_.load(std::memory_order_relaxed) >> k) & 1;
            out = fadingNow ? (plain >= 0.5f ? "Fading" : "Back in") : (plain >= 0.5f ? "On" : "Off");
            return true;
        }
        case kInitLayer:
        {   // the pads say what the last tap reset ("Water reset"), else what they do
            static const char* const kName[8] = {"", "Water", "Stars", "Grain", "Strings", "Texture", "Cosmos", "City"};
            const int k = initShown_.load(std::memory_order_relaxed);
            if (iv >= 1 && iv <= 7) out = kName[iv];
            else out = k >= 1 && k <= 7 ? std::string(kName[k]) + " reset" : std::string("Tap a layer");
            return true;
        }
        case kMuteFade: out = secsText(plain); return true;
        case kSwellIn: out = plain <= 0.0f ? "Off" : "Swell " + secsText(plain); return true;
        case kFadeOut:
        {
            const int f = fadeSnap_.load(std::memory_order_relaxed);
            if (f == -1 && plain >= 0.5f) out = "Silent";
            else if (f > 0 && f < 10000 && plain >= 0.5f) out = "Fading " + clockText(f);
            else if (f >= 10000 && plain < 0.5f) out = "Back " + clockText(f - 10000);
            else out = plain >= 0.5f ? "On" : "Off";
            return true;
        }
        case kFadeTime: out = secsText(plain); return true;
        case kSafety:
        {
            if (plain < 0.5f) { out = "Off"; return true; }
            const int db = sfSnap_.load(std::memory_order_relaxed);
            out = db >= 1 ? "Caught -" + std::to_string(db) + " dB" : "On";
            return true;
        }
        case kSeamless: out = plain <= 0.0f ? "Off" : "Glide " + secsText(plain); return true;
        case kSetList:
        {
            if (iv < 1 || iv > 8) { out = "None"; return true; }
            const int pr = p.whole(kFav1 + iv - 1);
            const std::vector<std::string>& names = p.names();
            std::string nm = pr >= 0 && pr < (int)names.size() ? names[(size_t)pr] : std::string("?");
            if (nm.size() > 4 && nm[3] == ' ') nm = nm.substr(4);   // "DRM Velvet Sky" -> "Velvet Sky"
            out = std::to_string(iv) + " " + nm;
            return true;
        }
        case kSound:
        {   // the sound playing, whatever the page lists; "Next:" while it waits for the bar line
            const int pr = soundShown();
            out = (barSnap_.load(std::memory_order_relaxed) & 4) != 0 ? "Next: " : "";
            out += pr >= 0 && pr < (int)sounds_.size() && sounds_.label(pr)[0] ? std::string(sounds_.label(pr)) : p.names()[(size_t)pr];
            return true;
        }
        default: return false;   // choices: their names; DUO: Nebula's
    }
}
