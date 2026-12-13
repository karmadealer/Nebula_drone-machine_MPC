// 1.77 part of duotest.cpp: the BED you make yourself (SET AS BED, EDIT, NEW CHORD). Not a standalone header.
#pragma once

// The held notes of an engine, sorted.
static std::string held(Nebula& n)
{
    std::vector<int> v;
    for (auto& x : n.vox_) if (x.env.isActive() && (x.held || x.gate)) v.push_back(x.note);
    std::sort(v.begin(), v.end());
    std::string s; for (int k : v) s += std::to_string(k) + " ";
    return s;
}
static bool setBed(Inst& a)
{
    a.set(iSet, 1.0f);
    for (int k = 0; k < 3000; ++k)
    {
        a.run(B);
        if (N(a).setSt_ == 0 && !N(a).setReq_) return N(a).bedSt_ == 2 && a.get(iDuo) == 1.0f;
        if (N(a).bedSt_ == 1) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}
// All values of an engine that belong to its sound.
static std::vector<float> vals(Nebula& n)
{
    std::vector<float> v;
    for (int i = 0; i < Nebula::kNumParams; ++i) v.push_back(Nebula::isGlobal(i) ? 0.0f : n.getNormalised(i));
    return v;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b, size_t from = 0)
{
    double e = 0, s = 1e-20;
    for (size_t i = from; i < std::min(a.size(), b.size()); ++i) { e += (double)(a[i] - b[i]) * (a[i] - b[i]); s += (double)b[i] * b[i]; }
    return 10.0 * std::log10(e / s + 1e-30);
}
static void drone(Inst& a, const char* prog)
{
    a.prog(byName(a, prog)); a.run(B);
    key(a, 38); key(a, 45); key(a, 53);
}

static void bedTests()
{
    const int iCut = P("Cutoff"), iSound = P("Sound"), iType = P("Sound Type"), iPat = P("Chord Prog"), iMaster = P("Master"), iQual = P("Quality");
    CHECK(iSet == 439 && iEdit == 440 && iNew == 441 && iBy == 442 && iView == 443 && numParams() >= 444, "parameters 439-443");
    {   // the sound goes on sample by sample. The reference: the same drone, kept by HOLD, with no SET.
        for (const char* nm : {"DST Colony Brass", "COS Deep Space Drone", "PRG Pop Drone", "NEB Soft Glow"})
        {
            std::vector<float> L[2], R[2];
            for (int w = 0; w < 2; ++w)
            {
                Inst a; a.playing = true; drone(a, nm); a.set(iCut, 0.61f); a.render((int)(3 * SR), L[w], R[w]);
                a.set(w ? iHold : iSet, 1.0f);
                a.render((int)(1 * SR), L[w], R[w]);   // the engine is made in the first milliseconds of real time
                waitBed(a);
                if (w) { up(a, 38); up(a, 45); up(a, 53); }   // the player lets go: the reference holds on
                a.render((int)(8 * SR), L[w], R[w]);
                if (!w) CHECK(N(a).bedSt_ == 2 && N(a).setSt_ == 0 && held(N(a).bedE()) == "38 45 53 ", (std::string(nm) + ": SET AS BED, the notes are the BED's").c_str());
            }
            const double d = diffDb(L[0], L[1]);
            printf("      %-22s difference to the drone left alone: %.0f dB\n", nm, d);
            CHECK(d < -60.0 && peak(L[0]) > 0.01f, "it goes on exactly as it was: no gap, no restart, no jump");
        }
    }
    {   // the way it is meant to be used
        Inst a; a.set(iScale, chN(1, 6)); drone(a, "ABY Dark Matter"); a.set(iCut, 0.42f); sec(a, 1);
        const float cut = a.get(iCut);
        CHECK(setBed(a) && N(a).getInt(Nebula::kBedFrom) == 0 && a.textNow(iSet) == "BED is set" && std::lround(a.get(iView) * 2) == 1, "SET AS BED switches DUO on, Chords By: As Played");
        up(a, 38); up(a, 45); up(a, 53); sec(a, 0.2);
        CHECK(held(N(a).bedE()) == "38 45 53 " && held(N(a).soloE()).empty() && soloNotes(a) == 0, "keys up: the BED plays on, the SOLO is free");
        CHECK(a.get(iCut) == cut && a.get(iHold) == 0.0f, "the SOLO starts as the same sound, HOLD off");
        const auto bed0 = vals(N(a).bedE());
        a.prog(byName(a, "DST Colony Brass")); sec(a, 0.5); a.set(iCut, 0.8f); key(a, 74); sec(a, 0.5);
        CHECK(vals(N(a).bedE()) == bed0 && soloNotes(a) == 1 && held(N(a).bedE()) == "38 45 53 ", "another SOLO sound, its knobs and keys: the BED does not change");
        const int disp = g_dispUpd;
        edit(a, true); CHECK(g_dispUpd > disp && std::lround(a.get(iView) * 2) == 2 && a.textNow(iEdit) == "BED", "EDIT BED: the host is told to read everything again, at once");
        CHECK(a.get(iCut) == cut && a.e->dispatcher(a.e, effGetProgram, 0, 0, nullptr, 0) == byName(a, "ABY Dark Matter") && a.textNow(iSound) == "Dark Matter", "the knobs, the program and SOUNDS show the BED");
        a.set(iCut, 0.8f); CHECK(a.get(iCut) == cut, "a late value of the other sound is dropped");
        sec(a, 0.1); a.set(iCut, 0.33f); a.run(B);
        CHECK(std::fabs(N(a).bedE().getNormalised(iCut) - 0.33f) < 1e-5f && std::fabs(N(a).soloE().getNormalised(iCut) - 0.8f) < 1e-5f, "then a knob moves the BED alone");
        up(a, 74); key(a, 77); sec(a, 0.1); CHECK(soloNotes(a) == 1 && held(N(a).bedE()) == "38 45 53 ", "the keyboard still plays the SOLO"); up(a, 77);
        a.prog(byName(a, "FRZ Glacier Hymn")); sec(a, 0.3);
        CHECK(N(a).bedE().currentProgram() == byName(a, "FRZ Glacier Hymn") && N(a).soloE().currentProgram() == byName(a, "DST Colony Brass") && held(N(a).bedE()) == "38 45 53 " && N(a).bedE().live_.gliding(), "the MPC's program list changes the BED, gliding, its notes go on");
        sec(a, 1); a.set(iSet, 1.0f); sec(a, 0.1); CHECK(a.textNow(iSet) == "This is the BED" && N(a).setSt_ == 0, "SET AS BED while editing the BED says so");
        edit(a, false); sec(a, 0.1); CHECK(std::fabs(a.get(iCut) - 0.8f) < 1e-5f, "EDIT SOLO: the SOLO as it was left");
        sec(a, 3); a.set(iSet, 1.0f); sec(a, 0.1); CHECK(a.textNow(iSet) == "Hold a chord" && N(a).setSt_ == 0, "SET AS BED with no note says what to do");
        // the old BED makes way for a new one
        key(a, 43); key(a, 50); sec(a, 0.2); CHECK(setBed(a) && held(N(a).bedE()) == "43 50 " && held(N(a).soloE()).empty(), "pressed again with new notes: they are the BED now");
        CHECK(N(a).bedE().currentProgram() == byName(a, "DST Colony Brass"), "with the sound that was the SOLO"); up(a, 43); up(a, 50);
    }
    {   // EDIT to and fro: every value of both sounds
        Inst a; drone(a, "COS Event Horizon"); sec(a, 0.3); setBed(a); up(a, 38); up(a, 45); up(a, 53);
        a.prog(byName(a, "DST Skyline")); sec(a, 0.5); edit(a, true); sec(a, 0.1);
        int bad = 0;
        std::vector<int> ids;
        for (int i = 0; i < Nebula::kNumParams; ++i) if (N(a).live_.progSet()[i] && !Nebula::isGlobal(i)) ids.push_back(i);
        auto v = [&](int i, int bed) { const auto& p = N(a).param(i); return p.toNormalised(p.toPlain((float)((i * 37 + bed * 41) % 97) / 96.0f)); };
        for (int bed = 1; bed >= 0; --bed) { edit(a, bed); sec(a, 0.1); for (int i : ids) a.e->setParameter(a.e, i, v(i, bed)); a.run(B); }
        sec(a, 0.5);
        const auto s0 = vals(N(a).soloE()), b0 = vals(N(a).bedE());
        for (int k = 0; k < 200; ++k)
        {
            const bool bed = !(k & 1);
            edit(a, bed); a.run(k % 3 ? B : 37);
            Nebula& e = bed ? N(a).bedE() : N(a).soloE();
            for (int i : ids) bad += a.get(i) != e.getNormalised(i);
        }
        const auto s1 = vals(N(a).soloE()), b1 = vals(N(a).bedE());
        int ds = 0, db = 0, same = 0;
        for (int i : ids) { ds += s0[i] != s1[i]; db += b0[i] != b1[i]; same += s1[i] == b1[i]; }
        printf("      %zu values a side, %d alike by chance\n", ids.size(), same);
        CHECK(bad == 0 && ds == 0 && db == 0 && same < (int)ids.size() / 2, "EDIT 200 times: every value of both sounds is intact");
    }
    {   // 1.77.1 As Played: the chord controls are off the screen, their Q-Links still turn them: nothing to hear
        std::vector<float> L[2], R[2];
        Inst o; drone(o, "NEB Soft Glow"); sec(o, 1); setBed(o); up(o, 38); up(o, 45); up(o, 53); auto st = o.chunk();
        for (int w = 0; w < 2; ++w)
        {
            Inst a; a.playing = true; a.load(st); a.run(B); key(a, 69); sec(a, 2);
            for (int k = 0; k < 20; ++k)
            {
                if (w) for (int i : {iWalk, iBars, iChord, iGlide, iPedal}) a.set(i, (float)((k * 3 + i) % 8) / 7.0f);
                a.render((int)(0.2 * SR), L[w], R[w]);
            }
            CHECK(held(N(a).bedE()) == "38 45 53 " && a.get(iBy) == 0.0f, "As Played: the BED keeps its notes");
        }
        CHECK(L[0] == L[1] && R[0] == R[1] && peak(L[0]) > 0.01f, "As Played: Progression, Chord Bars, BED Chord, Chord Glide and Pedal change nothing, bit for bit");
    }
    {   // EDIT makes no sound
        std::vector<float> L[2], R[2];
        Inst o; drone(o, "NEB Soft Glow"); sec(o, 1); setBed(o); up(o, 38); up(o, 45); up(o, 53); auto st = o.chunk();
        for (int w = 0; w < 2; ++w)
        {
            Inst a; a.load(st); a.run(B); key(a, 69); sec(a, 2);
            for (int k = 0; k < 20; ++k) { if (w) edit(a, !(k & 1)); a.render((int)(0.2 * SR), L[w], R[w]); }
        }
        printf("      EDIT 20 times against never: %.0f dB\n", diffDb(L[0], L[1]));
        CHECK(diffDb(L[0], L[1]) < -80.0, "EDIT cannot be heard");
    }
    {   // SET while keys are struck: what is played meanwhile belongs to the new SOLO
        Inst a; drone(a, "ABY Dark Matter"); sec(a, 0.5); a.set(iSet, 1.0f); a.run(B);
        up(a, 38); up(a, 45); up(a, 53); key(a, 72); a.run(B); a.prog(byName(a, "DST Colony Brass"));
        CHECK(a.e->dispatcher(a.e, effGetProgram, 0, 0, nullptr, 0) == byName(a, "DST Colony Brass"), "a program chosen at once is shown");
        for (int k = 0; k < 2000 && N(a).setSt_ != 0; ++k) { a.run(B); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
        sec(a, 0.05);
        CHECK(held(N(a).bedE()) == "38 45 53 " && held(N(a).soloE()) == "72 " && N(a).soloE().currentProgram() == byName(a, "DST Colony Brass") && N(a).bedE().currentProgram() == byName(a, "ABY Dark Matter"), "played and chosen while the SOLO is made: they arrive there");
        up(a, 72); a.run(B); CHECK(soloNotes(a) == 0 && N(a).soloE().vox_.keysDown() == 0, "and no note hangs");
    }
    {   // a HOLD drone, Chord Prog, its own key
        Inst a; a.playing = true; a.prog(byName(a, "PRG Pop Drone")); a.run(B); a.set(iHold, 1.0f); a.run(B); key(a, 48); key(a, 55); sec(a, 0.2); up(a, 48); up(a, 55); sec(a, 0.5);
        const int root = N(a).getInt(Nebula::kRoot);
        CHECK(setBed(a) && held(N(a).bedE()) == "48 55 ", "a drone HOLD keeps can be set with no key down");
        a.prog(byName(a, "DST Skyline")); a.run(B); a.set(iRoot, chN((root + 5) % 12, 12));
        std::set<int> deg; for (int k = 0; k < 200; ++k) { sec(a, 0.1); deg.insert(N(a).bedE().vox_.prog().deg()); }
        CHECK(N(a).bedE().vc_.progPat != 0 && deg.size() >= 3 && N(a).bedE().getInt(Nebula::kRoot) == root, "As Played: the BED goes on with its own Chord Prog and key");
        CHECK(a.get(iPat) == 0.0f || N(a).soloE().getInt(Nebula::kRoot) != root, "the SOLO has its own");
        a.playing = false; sec(a, 0.5); CHECK(held(N(a).bedE()) == "48 55 ", "stop: the BED plays on");
    }
    {   // NEW CHORD, HOLD and RELEASE of the BED
        Inst a; drone(a, "COS Deep Space Drone"); sec(a, 0.5); setBed(a); up(a, 38); up(a, 45); up(a, 53); key(a, 76); sec(a, 0.2);
        a.set(iNew, 1.0f); a.run(B); CHECK(a.textNow(iNew) == "Play a chord", "NEW CHORD waits for the keys");
        key(a, 41); sec(a, 0.05); key(a, 48); up(a, 76); sec(a, 0.05); key(a, 56); up(a, 41); sec(a, 0.1);
        CHECK(held(N(a).bedE()) == "41 48 56 " && soloNotes(a) == 0 && N(a).soloE().vox_.keysDown() == 0, "the keys play the BED; a solo key held before is let go as usual");
        up(a, 48); up(a, 56); sec(a, 0.1); key(a, 60); sec(a, 0.1);
        CHECK(a.get(iNew) == 0.0f && held(N(a).bedE()) == "41 48 56 " && held(N(a).soloE()) == "60 ", "all keys up: done, the keyboard is the SOLO's again"); up(a, 60);
        edit(a, true); sec(a, 0.1); CHECK(a.get(iHold) == 1.0f, "EDIT BED shows HOLD on");
        a.set(iHold, 0.0f); sec(a, 0.1); CHECK(held(N(a).bedE()).empty(), "HOLD off lets the BED go");
        a.set(iHold, 1.0f); sec(a, 0.1); CHECK(held(N(a).bedE()) == "41 48 56 ", "HOLD on brings its chord back");
        a.set(iRel, a.get(iRel) > 0.5f ? 0.0f : 1.0f); sec(a, 0.1); CHECK(held(N(a).bedE()).empty() && a.get(iHold) == 0.0f, "RELEASE lets it go too"); a.set(iHold, 1.0f); sec(a, 0.1);
        by(a, 0); sec(a, 0.1); key(a, 43); up(a, 43); sec(a, 0.2); CHECK(notes(a)[1] > 0 && chordNow(a) > 0, ("Left Hand: the key's chords, " + show(notes(a))).c_str());
        by(a, -1); sec(a, 0.1); CHECK(held(N(a).bedE()) == "41 48 56 " && notes(a)[1] < 0, "As Played again: the chord that was played");
        by(a, 2); sec(a, 0.5); a.set(iNew, 1.0f); a.run(B); key(a, 50); key(a, 57); sec(a, 0.1); up(a, 50); up(a, 57); sec(a, 0.1); CHECK(held(N(a).bedE()) == "50 57 " && a.get(iBy) == 0.0f, "NEW CHORD from Auto goes back to As Played");
        a.set(iNew, 1.0f); a.run(B); key(a, 40); a.midi(0xB0, 123, 0); a.run(B); CHECK(a.get(iNew) == 0.0f, "All Notes Off ends NEW CHORD"); key(a, 70); a.run(B); CHECK(soloNotes(a) == 1, "and the keys play the SOLO"); up(a, 70); up(a, 40);
        {   // 1.79 Chord Pad: its note taps NEW CHORD and never plays
            const int iPad = P("Chord Pad");
            CHECK(iPad == 444, "Chord Pad is parameter 444");
            a.set(iPad, 65.0f / 128.0f); a.run(B); CHECK(a.textNow(iPad) == "E3 (64)", ("Chord Pad shows its note: " + a.textNow(iPad)).c_str());
            sec(a, 0.1); key(a, 64); a.run(B); CHECK(a.get(iNew) == 1.0f && soloNotes(a) == 0, "a tap of the Chord Pad arms NEW CHORD; its note does not play");
            up(a, 64); a.run(B); key(a, 64); a.run(B); CHECK(a.get(iNew) == 0.0f, "a second tap before a key disarms it"); up(a, 64); a.run(B);
            key(a, 64); up(a, 64); a.run(B); key(a, 43); sec(a, 0.05); key(a, 47); sec(a, 0.05); up(a, 43); up(a, 47); sec(a, 0.1);
            CHECK(held(N(a).bedE()) == "43 47 " && a.get(iNew) == 0.0f, ("the chord after a tap is the BED's: " + held(N(a).bedE())).c_str());
            a.set(iPad, 0.0f); a.run(B); key(a, 64); a.run(B); CHECK(soloNotes(a) == 1, "Chord Pad Off: the note plays again"); up(a, 64); a.run(B);
        }
        a.set(iDuo, 0.0f); sec(a, 2); CHECK(N(a).bedSt_ == 0 && a.get(iEdit) == 0.0f && a.get(iView) == 0.0f, "DUO off: the BED rests, the screen is the SOLO's");
        duoOn(a); sec(a, 0.1); CHECK(!held(N(a).bedE()).empty(), ("DUO on: the BED is back with its chord " + held(N(a).bedE())).c_str());
    }
    {   // shared values, FADE OUT
        Inst a; drone(a, "ABY Dark Matter"); sec(a, 0.5); setBed(a); up(a, 38); up(a, 45); up(a, 53); edit(a, true); sec(a, 0.1);
        a.set(iQual, 0.0f); sec(a, 0.1); CHECK(N(a).bedE().getNormalised(iQual) == 0.0f && N(a).soloE().getNormalised(iQual) == 0.0f, "Quality is shared");
        a.set(iMaster, 0.3f); sec(a, 0.1); CHECK(N(a).soloE().getNormalised(iMaster) != N(a).bedE().getNormalised(iMaster), "Master belongs to each sound");
        edit(a, false); key(a, 70); a.set(P("Fade Time"), 0.0f); a.set(P("FADE OUT"), 1.0f); sec(a, 5.5);
        std::vector<float> L, R; a.render(B * 20, L, R); CHECK(peak(L) < 1e-4f && held(N(a).bedE()).empty(), "FADE OUT fades both and lets the BED go"); up(a, 70);
    }
    {   // a project: both sounds, the notes, every value
        for (int swaps = 1; swaps <= 2; ++swaps)
        {
            Inst a; drone(a, "COS Event Horizon"); a.set(iCut, 0.37f); sec(a, 0.5); setBed(a); up(a, 38); up(a, 45); up(a, 53); a.prog(byName(a, "DST Skyline")); sec(a, 0.5);
            if (swaps == 2) { sec(a, 2.5); key(a, 40); key(a, 47); sec(a, 0.2); setBed(a); up(a, 40); up(a, 47); a.prog(byName(a, "DST Neon Tower")); sec(a, 0.5); }
            a.set(iCut, 0.71f); a.set(iDrama, 0.8f); a.set(iVol, 0.7f); edit(a, true); sec(a, 0.1); a.set(P("Resonance"), 0.23f); sec(a, 3);
            auto st = a.chunk();
            for (int play = 0; play < 2; ++play)
            {   // into a new instance, and into one that already plays another DUO
                Inst b; if (play) { drone(b, "ABY Dark Matter"); sec(b, 0.3); setBed(b); up(b, 38); up(b, 45); up(b, 53); sec(b, 0.2); }
                b.load(st); b.run(B); b.run(B); sec(b, play ? 1.0 : 0.05);
                const auto s0 = vals(N(a).soloE()), b0 = vals(N(a).bedE()), s1 = vals(N(b).soloE()), b1 = vals(N(b).bedE());
                int ds = 0, db = 0; std::string who;
                for (int i = 0; i < Nebula::kNumParams; ++i) if (N(a).live_.progSet()[i]) { if (s0[i] != s1[i]) { ++ds; who += N(a).param(i).name + " "; } if (b0[i] != b1[i]) { ++db; who += "BED " + N(a).param(i).name + " "; } }
                CHECK(ds == 0 && db == 0, ((play ? "loaded over a playing DUO: every value of both sounds " : "a project: every value of both sounds ") + who).c_str());
                CHECK(held(N(b).bedE()) == held(N(a).bedE()) && held(N(b).soloE()).empty() && b.get(iEdit) == 0.0f && std::fabs(b.get(iDrama) - 0.8f) < 1e-4f && b.textNow(iProg) == a.textNow(iProg), ("its notes " + held(N(b).bedE()) + "and settings").c_str());
                auto again = b.chunk(); Inst c; c.load(again); sec(c, 0.05); CHECK(held(N(c).bedE()) == held(N(a).bedE()), "saved and opened once more");
                if (!play) { Inst d; d.load(st); auto un = d.chunk(); Inst f; f.load(un); sec(f, 0.05); CHECK(vals(N(f).bedE())[iCut] == b0[iCut] && held(N(f).bedE()) == held(N(a).bedE()), "saved again before it played"); }
            }
            // one sound (a preset saved with DUO off) into the BED
            Inst p; p.prog(byName(p, "FRZ Ice Cathedral")); p.run(B); p.set(iCut, 0.55f); p.run(B); auto one = p.chunk();
            const auto s0 = vals(N(a).soloE()); const std::string h0 = held(N(a).bedE());
            a.load(one); sec(a, 0.2);
            CHECK(std::fabs(N(a).bedE().getNormalised(iCut) - 0.55f) < 1e-4f && vals(N(a).soloE())[iCut] == s0[iCut] && held(N(a).bedE()) == h0 && a.get(iDuo) == 1.0f && std::fabs(a.get(iDrama) - 0.8f) < 1e-4f, "EDIT BED, then one of your presets: the BED takes its sound and keeps its notes");
            // DUO off, saved, opened, on again
            edit(a, false); a.set(iDuo, 0.0f); sec(a, 2); auto rest = a.chunk(); Inst q; q.load(rest); sec(q, 0.2); duoOn(q); sec(q, 0.1);
            CHECK(held(N(q).bedE()) == h0 && std::fabs(N(q).bedE().getNormalised(iCut) - 0.55f) < 1e-4f, "saved while DUO is off: the BED is there when DUO comes on");
        }
    }
    {   // rate change, suspend and resume with the places changed
        Inst a; drone(a, "ABY Dark Matter"); sec(a, 0.5); setBed(a); up(a, 38); up(a, 45); up(a, 53); a.prog(3); sec(a, 0.3);
        a.e->dispatcher(a.e, effMainsChanged, 0, 0, nullptr, 0); a.e->dispatcher(a.e, effSetSampleRate, 0, 0, nullptr, 48000.0f); a.e->dispatcher(a.e, effMainsChanged, 0, 1, nullptr, 0);
        std::vector<float> L, R; a.render((int)SR * 2, L, R);
        CHECK(held(N(a).bedE()) == "38 45 53 " && N(a).soloE().sr_ == 48000.0f && N(a).bedE().sr_ == 48000.0f && N(a).soloE().currentProgram() == 3 && peak(L) > 0.01f, "another sample rate: the BED comes back with its chord");
    }
    {   // the host's other thread: values, texts, saves and loads while it plays
        Inst a; drone(a, "COS Event Horizon"); sec(a, 0.3); setBed(a); up(a, 38); up(a, 45); up(a, 53); a.prog(5); sec(a, 0.3);
        auto st = a.chunk();
        std::atomic<bool> stop{false}; std::atomic<int> n{0};
        std::thread t([&] { uint32_t x = 7; auto rnd = [&] { x = x * 1664525u + 1013904223u; return x >> 8; };
            while (!stop) { const int i = (int)(rnd() % (unsigned)Nebula::kNumParams); char b[256] = {}; a.e->dispatcher(a.e, effGetParamDisplay, i, 0, b, 0); (void)a.e->getParameter(a.e, i);
                switch (rnd() % 24) { case 0: a.set(iEdit, (float)(rnd() & 1)); break; case 1: a.set(iSet, 1.0f); break; case 2: a.set(iCut, (float)(rnd() % 100) * 0.01f); break; case 3: a.prog((int)(rnd() % 190)); break;
                    case 4: if (rnd() % 8 == 0) { void* p; a.e->dispatcher(a.e, effGetChunk, 0, 0, &p, 0); } break; case 5: if (rnd() % 30 == 0) a.e->dispatcher(a.e, effSetChunk, 0, (VstIntPtr)st.size(), st.data(), 0); break;
                    case 6: by(a, (int)(rnd() % 4) - 1); break; case 7: if (rnd() % 10 == 0) a.set(iDuo, (float)(rnd() & 1)); break; case 8: a.set(iNew, 1.0f); break; }
                ++n; std::this_thread::sleep_for(std::chrono::microseconds(300)); } });
        bool fin = true; float pk = 0; std::vector<float> L, R;
        for (int k = 0; k < 900; ++k) { const int nt = 40 + (k * 7) % 40; key(a, nt); L.clear(); R.clear(); a.render(1024, L, R); fin = fin && finite(L) && finite(R); pk = std::max(pk, peak(L)); up(a, nt); L.clear(); R.clear(); a.render(512, L, R); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
        stop = true; t.join();
        for (int k = 0; k < 3000 && N(a).setSt_ != 0; ++k) { a.run(B); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
        sec(a, 0.5);
        printf("      %d calls from another thread while playing, peak %.2f\n", n.load(), pk);
        CHECK(fin && pk <= 1.0f && N(a).soloE().vox_.keysDown() == 0 && soloNotes(a) == 0, "values, programs, saves and loads from another thread: no crash, no stuck note");
    }
}

// Projects of an older version: DUO off and on, every way of giving chords.
static void oldProjects(const char* dll)
{
    HMODULE h = LoadLibraryA(dll);
    const MainFn f = h ? (MainFn)GetProcAddress(h, "VSTPluginMain") : nullptr;
    CHECK(f, dll);
    if (!f) return;
    const std::string v = dll;
    Inst probe(f);
    const int duo = probe.findParam("DUO"), leads = duo < 0 ? 0 : probe.findParam("DUO Pair") < 0 ? 2 : 4, cut = P("Cutoff");
    {
        Inst a(f); a.prog(byName(a, "DST Skyline")); a.run(B); a.set(cut, 0.44f); a.run(B); auto st = a.chunk();
        Inst b; b.load(st); sec(b, 0.1); CHECK(b.get(iDuo) == 0.0f && N(b).two_ == nullptr && std::fabs(b.get(cut) - 0.44f) < 1e-4f && b.get(iBy) == 0.0f, (v + ": a project without DUO").c_str());
    }
    for (int m = 0; m < leads; ++m)
    {
        std::vector<float> L[2], R[2];
        for (int w = 0; w < 2; ++w)
        {
            Inst a(f); a.prog(byName(a, "DST Colony Brass")); a.set(iScale, chN(1, 6)); a.set(iFrom, chN(m, leads)); bedProg(a, byName(a, "ABY Dark Matter")); a.set(iChord, chN(4, 9)); a.set(duo, 1.0f); auto st = a.chunk();
            Inst b(w ? f : nullptr); b.load(st); b.run(B);
            if (!w) CHECK(N(b).bedSt_ == 2 && std::lround(b.get(iBy) * 3) == (m == 3 ? 2 : m + 1) && N(b).bedE().currentProgram() == byName(b, "ABY Dark Matter") && notes(b)[1] > 0 && (m == 2 || chordNow(b) == 4),
                          (v + (m == 0 ? ": Left Hand" : m == 1 ? ": Pads" : m == 2 ? ": Auto" : ": Follow opens with its chord held")).c_str());
            if (m == 3) { if (!w) { key(b, 70); sec(b, 8); up(b, 70); CHECK(chordNow(b) == 4, "and it stays, whatever the solo plays"); } continue; }
            for (int k = 0; k < 6; ++k) { key(b, 36 + (k * 5) % 8); key(b, 62 + (k * 7) % 17); b.render((int)(0.4 * SR), L[w], R[w]); up(b, 36 + (k * 5) % 8); up(b, 62 + (k * 7) % 17); b.render((int)(0.2 * SR), L[w], R[w]); }
        }
        if (m < 3) { const double d = diffDb(L[0], L[1]); printf("      sound against that version: difference %.0f dB\n", d); CHECK(d < -25.0, "it sounds as it did (one output stage now, not two)"); }
    }
}
