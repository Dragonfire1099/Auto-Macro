#pragma once
#include "dp/dynamics.hpp"

namespace dp {

struct Level {
    std::vector<Obj> objs;
    std::vector<Obj> portals;
    std::vector<Obj> pads;
    std::vector<Obj> orbs;
    std::vector<Obj> speeds;
    std::vector<Obj> slopes;

    std::vector<Obj> coins;

    std::vector<int> coinDyn;
    Dynamics dyn;

    std::vector<double> topAhead;
    double bucketX0 = 0.0;
    double maxX = 0;

    double maxY = 0;

    std::string unsupported;

    std::vector<GpHandoff> gpHandoff;
};

inline std::array<std::unique_ptr<Level>, 4> g_frameLv;

inline Level* g_baseLv = nullptr;

inline unsigned long long g_levelGen = 0;
inline Level* levelOfFrame(int f) {
    f &= 3;
    return f == 0 ? g_baseLv : g_frameLv[(size_t)f].get();
}

inline Level& frameLevel(Level& L0, int f) {
    f &= 3;
    if (f == 0) return L0;
    auto& slot = g_frameLv[(size_t)f];
    if (!slot) {
        auto p = std::make_unique<Level>();
        auto turnVec = [&](const std::vector<Obj>& src, std::vector<Obj>& dst) {
            dst = src;
            for (Obj& o : dst) turnObj(o, f);
            std::sort(dst.begin(), dst.end(),
                      [](const Obj& a, const Obj& b) { return a.cx < b.cx; });
        };
        turnVec(L0.objs, p->objs);

        std::erase_if(p->objs, [](const Obj& o) { return o.oneway == 2; });
        turnVec(L0.portals, p->portals);
        turnVec(L0.pads, p->pads);
        turnVec(L0.orbs, p->orbs);
        turnVec(L0.speeds, p->speeds);
        turnVec(L0.slopes, p->slopes);
        p->dyn = L0.dyn;
        p->dyn.turn(f);
        double mx = -1e18, my = -1e18;
        for (const Obj& o : p->objs) {
            mx = std::max(mx, o.cx + o.hw);
            my = std::max(my, o.cy + o.hh);
        }
        p->maxX = mx; p->maxY = my;
        {
            double lo = 1e18, hi = -1e18;
            for (const Obj& o : p->objs) {
                lo = std::min(lo, o.cx - o.hw);
                hi = std::max(hi, o.cx + o.hw);
            }
            if (lo < hi) {
                p->bucketX0 = lo;
                const size_t n = (size_t)((hi - lo) / 30.0) + 2;
                p->topAhead.assign(n, -1e18);
                for (const Obj& o : p->objs) {
                    long long i = (long long)((o.cx - lo) / 30.0);
                    if (i < 0) i = 0;
                    if (i >= (long long)n) i = (long long)n - 1;
                    p->topAhead[(size_t)i] =
                        std::max(p->topAhead[(size_t)i], o.cy + o.hh);
                }
                for (size_t i = n - 1; i-- > 0;)
                    p->topAhead[i] = std::max(p->topAhead[i], p->topAhead[i + 1]);
            }
        }
        lprintf("rotation: built frame %d (%zu colliders, %zu portals, "
                    "%zu moving)\n",
                    f, p->objs.size(), p->portals.size(), p->dyn.size());
        slot = std::move(p);
    }
    return *slot;
}

constexpr double kPadReach = 0.0;
constexpr double kOrbYellow = 11.18;

constexpr double kOrbGravity = 4.472;

constexpr double kOrbRadius = 19.5;

constexpr double kOrbRadiusMini = 17.8;
constexpr double kRingRedShip = 1.00;
constexpr double kRingRedShipMini = 1.40;
constexpr double kRingRedUfo = 1.02;
constexpr double kRingRedUfoMini = 1.36;

constexpr double kRingGreen = 1.00;
constexpr double kRingGreenShip = 0.70;
constexpr double kRingDropFly = 14.0;
constexpr double kRingDropUfo = 11.2;

}
