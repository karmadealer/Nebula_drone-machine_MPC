// LayerEngine: the sound layers of the synth bus.
//
//   generators   Water -> Cosmos -> Sky (Endless, Satellite) -> City -> Black Hole
//                added to the bus after the voices, Stars, noise and dust (renderGenerators(),
//                called once per render piece from Nebula::render()).
//   inserts      Colour -> [loop hook] -> Grain -> Strings
//                in place on the whole block, after the bus EQ and before the bus effects
//                (inserts(), called once per block from Nebula::processBlock()). The hook is
//                where Nebula's looper records and plays its take, so the loop goes through the
//                cloud, the strings and the effects.
//
// Every layer is skipped entirely while it is off and silent (its needsRun()): an idle layer
// costs one test and leaves the bus bit for bit as it was.
//
// Adding a layer: the class (prepare / reset / needsRun / render or process), a member here and
// one line in forEachGenerator() or inserts().
//
// The control code (Nebula's readParams / modulation ticks) still sets each layer's targets
// through the accessors; the stage classes are shared DSP blocks and know nothing of Nebula.
#pragma once

#include "NebulaTypes.h"
#include "NebulaColour.h"
#include "NebulaGrain.h"
#include "NebulaStrings.h"
#include "NebulaWater.h"
#include "NebulaCosmos.h"
#include "NebulaSky.h"
#include "NebulaCity.h"
#include "NebulaBlackHole.h"

#include <algorithm>
#include <cstdint>

class LayerEngine
{
public:
    // The only place the layers allocate (echo lines, string delay lines, grain buffers).
    // grainRing / strRing: Nebula's per-FX-tick modulation rings (NebulaGrid::kRing entries),
    // read by Grain and Strings when they latch on the 128 grid.
    void prepare(float sr, const nebula::GrainCloud::Mod* grainRing, const nebula::SympStrings::Mod* strRing)
    {
        colour_.prepare(sr);
        grain_.prepare(sr);
        grain_.modRing = grainRing; grain_.modMask = NebulaGrid::kRing - 1;
        strings_.modRing = strRing; strings_.modMask = NebulaGrid::kRing - 1;
        strings_.prepare(sr);
        water_.prepare(sr);
        cos_.prepare(sr);
        sky_.prepare(sr);
        city_.prepare(sr);
        bh_.prepare(sr);
    }

    // Water, Cosmos, Sky and City silent at their targets (a hard reset). The Black Hole and
    // the inserts are reset by Nebula, between its own control ticks.
    void resetGenerators() noexcept
    {
        water_.reset();
        cos_.reset();
        sky_.reset();
        city_.reset();
    }

    // Every bus generator, in render order.
    template <class F>
    void forEachGenerator(F&& f)
    {
        f(water_);
        f(cos_);
        f(sky_);
        f(city_);
        f(bh_);
    }

    // The generators into the bus, samples [from, from + n) of the block; phase = position of
    // `from` in its 32-sample chunk.
    void renderGenerators(float* outL, float* outR, int from, int n, int phase) noexcept
    {
        forEachGenerator([&](auto& g) { if (g.needsRun()) g.render(outL, outR, from, n, phase); });
    }

    // The inserts on the whole block, in place. clock = the block's first sample on the absolute
    // grid; colRing = Nebula's Colour ring (one entry per FX tick). loop(L, R, n) runs between
    // Colour and Grain, also in mono.
    template <class LoopHook>
    void inserts(float* L, float* R, int n, uint64_t clock, const nebula::Colour::Tick* colRing, LoopHook&& loop) noexcept
    {
        constexpr int kChunk = NebulaGrid::kChunk, kFxTick = NebulaGrid::kFxTick, kRing = NebulaGrid::kRing;
        // Colour: formant filter + tuned resonator, per chunk piece (processRun = the same samples
        // as process() one by one).
        if (colour_.needsRun() && R != L)
            for (int i = 0; i < n; )
            {
                const uint64_t c = clock + (uint64_t)i;
                const int ph = (int)(c % kChunk);
                if (ph == 0) colour_.tick(colRing[(c / kFxTick) & (kRing - 1)], (c % kFxTick) == 0);
                const int len = std::min(n - i, kChunk - ph);
                colour_.processRun(L + i, R + i, len, ph);
                i += len;
            }
        loop(L, R, n);
        if (grain_.needsRun() && R != L) grain_.process(L, R, n, clock);
        if (strings_.needsRun() && R != L) strings_.process(L, R, n, clock);
    }

    // The layers, for the control code that sets their targets and for the tests.
    nebula::Colour& colour() noexcept { return colour_; }
    nebula::GrainCloud& grain() noexcept { return grain_; }
    nebula::SympStrings& strings() noexcept { return strings_; }
    nebula::Water& water() noexcept { return water_; }
    nebula::Cosmos& cosmos() noexcept { return cos_; }
    nebula::Sky& sky() noexcept { return sky_; }
    nebula::City& city() noexcept { return city_; }
    nebula::BlackHole& blackHole() noexcept { return bh_; }
    const nebula::Colour& colour() const noexcept { return colour_; }
    const nebula::GrainCloud& grain() const noexcept { return grain_; }
    const nebula::SympStrings& strings() const noexcept { return strings_; }
    const nebula::Water& water() const noexcept { return water_; }
    const nebula::Cosmos& cosmos() const noexcept { return cos_; }
    const nebula::Sky& sky() const noexcept { return sky_; }
    const nebula::City& city() const noexcept { return city_; }
    const nebula::BlackHole& blackHole() const noexcept { return bh_; }

private:
    nebula::Colour colour_;          // formant filter + tuned resonator
    nebula::GrainCloud grain_;       // grain cloud
    nebula::SympStrings strings_;    // sympathetic strings
    nebula::Water water_;            // surface / deep water layers, Submerge
    nebula::Cosmos cos_;             // whistlers, magnetospheric chorus, pulsar, hiss, static
    nebula::Sky sky_;                // Endless (Shepard-Risset) and Satellite
    nebula::City city_;              // street beds and events
    nebula::BlackHole bh_;           // darkening low-pass, accretion disk, Hawking sparks
};
