#pragma once
#include "dp/step_shared.hpp"

namespace dp {

struct Fixup {
    float x, y, vy, dy, dvy;
    uint8_t in, mode, mini, flip, g, gAfter;

    uint8_t kill = 0;

    uint8_t dual = 0, gAfter2 = 255;
    float y2 = 0, vy2 = 0, dy2 = 0, dvy2 = 0;

    uint8_t in2 = 255;

    int kuid = -1;

    int ord = 0;
};

inline std::vector<Fixup> g_fixups;

inline std::vector<Fixup> g_fixupKills, g_fixupDeltas;
inline long long g_fixupHits = 0;

inline float g_fixupRotX[8] = {0, 0, 0, 0, 0, 0, 0, 0};
inline std::atomic<int> g_fixupRotSeen{0};

struct alignas(64) FixupCensusRow {
    long long call[4][2];
    long long hit[4][2];
    long long callRot, hitRot;
};
inline FixupCensusRow g_fixupCensus[kThreadSlots] = {};
inline float g_fixupCallRotX[8] = {0, 0, 0, 0, 0, 0, 0, 0};
inline std::atomic<int> g_fixupCallRotSeen{0};
inline FixupCensusRow fixupCensus() {
    FixupCensusRow t{};
    for (const FixupCensusRow& r : g_fixupCensus) {
        for (int f = 0; f < 4; ++f)
            for (int v = 0; v < 2; ++v) {
                t.call[f][v] += r.call[f][v];
                t.hit[f][v] += r.hit[f][v];
            }
        t.callRot += r.callRot;
        t.hitRot += r.hitRot;
    }
    return t;
}

inline thread_local int t_fixIn2 = -1;
inline bool fixupMatches(const Fixup& f, const State& s, int input) {
    if ((int)f.in != input || f.mode != s.mode || f.mini != s.mini
        || f.flip != s.flip || f.g != s.grounded)
        return false;
    if (f.in2 != 255 && t_fixIn2 >= 0 && (int)f.in2 != t_fixIn2) return false;

    if (f.dual != s.dual) return false;
    if (std::fabs((double)s.xAbs - (double)f.x) > 1.2) return false;
    if (std::fabs((double)s.y - (double)f.y) > 4.0) return false;
    if (std::fabs((double)s.vy - (double)f.vy) > 1.0) return false;
    if (f.dual) {
        if (std::fabs((double)s.y2 - (double)f.y2) > 4.0) return false;
        if (std::fabs((double)s.vy2 - (double)f.vy2) > 1.0) return false;
    }
    return true;
}
inline const Fixup* findFixup(const std::vector<Fixup>& v, const State& s,
                              int input) {
    const float lo = s.xAbs - 1.2f;
    auto it = std::lower_bound(
        v.begin(), v.end(), lo,
        [](const Fixup& f, float x) { return f.x < x; });

    const Fixup* best = nullptr;
    double bestD = 1e18;
    for (; it != v.end() && it->x <= s.xAbs + 1.2f; ++it)
        if (fixupMatches(*it, s, input)) {
            const double d =
                std::fabs((double)s.xAbs - (double)it->x) / 1.2
                + std::fabs((double)s.y - (double)it->y) / 4.0
                + std::fabs((double)s.vy - (double)it->vy) / 1.0;
            if (d < bestD) { bestD = d; best = &*it; }
        }
    return best;
}

inline const Obj* nearDynObjectPtr(const State& s, const StepCtx& K) {
    const double half = playerHalf(s.mode, s.mini != 0);
    const double px0 = (double)s.xAbs, px1 = px0 + (double)K.dxF;
    const double py0 = (double)s.y, py1 = py0 + (double)s.vy;
    const double pxLo = std::min(px0, px1) - half, pxHi = std::max(px0, px1) + half;
    const double pyLo = std::min(py0, py1) - half, pyHi = std::max(py0, py1) + half;
    for (const Obj* o : *K.near) {
        if (!o->dynObj) continue;

        if (o->recStatic && (long long)K.t <= g_groupsEndT) continue;
        const double hh = o->hh + std::fabs(o->dhh);
        const double oyLo = std::min(o->cy, o->cy - o->dcy) - hh, oyHi = std::max(o->cy, o->cy - o->dcy) + hh;
        if (o->cx + o->hw > pxLo && o->cx - o->hw < pxHi && oyHi > pyLo && oyLo < pyHi) return o;
    }
    return nullptr;
}

inline thread_local int g_fxBlockedUid = -1;

inline void takeRotX(std::atomic<int>& taken, float (&xs)[8], float x) {
    int n = taken.load(std::memory_order_relaxed);
    while (n < 8 && !taken.compare_exchange_weak(n, n + 1, std::memory_order_relaxed)) {}
    if (n < 8) xs[n] = x;
}

inline void noteFixupFrame(const State& s) {
    const unsigned f = (unsigned)s.frame;
    FixupCensusRow& row = g_fixupCensus[g_threadSlot & (kThreadSlots - 1)];
    if (f < 4) ++row.hit[f][s.rev ? 1 : 0];
    if (f != 0) {
        ++row.hitRot;
        takeRotX(g_fixupRotSeen, g_fixupRotX, s.xAbs);
    }
}

inline void noteFixupCall(const State& s) {
    const unsigned f = (unsigned)s.frame;
    FixupCensusRow& row = g_fixupCensus[g_threadSlot & (kThreadSlots - 1)];
    if (f < 4) ++row.call[f][s.rev ? 1 : 0];
    if (f != 0) {
        ++row.callRot;
        takeRotX(g_fixupCallRotSeen, g_fixupCallRotX, s.xAbs);
    }
}

inline std::unordered_set<int> g_dynKillUids;

inline std::atomic<long long> g_fixKillStale{0};

inline bool killerOff(int uid, const StepCtx& K) {
    if (!g_dynKillUids.count(uid)) return false;
    auto in = [&](const std::vector<const Obj*>* v) {
        if (v)
            for (const Obj* o : *v)
                if (o->uid == uid) return true;
        return false;
    };
    return !(in(K.near) || in(K.slopes) || in(K.orbs) || in(K.pads) || in(K.ports) || in(K.speeds) || in(K.nearSolid));
}

inline const Fixup* findKillRecord(const State& s, int input, const StepCtx* K) {
    if (!g_fixKillWorld || !K) return findFixup(g_fixupKills, s, input);
    const std::vector<Fixup>& v = g_fixupKills;
    const float lo = s.xAbs - 1.2f;
    auto it = std::lower_bound(v.begin(), v.end(), lo, [](const Fixup& f, float x) { return f.x < x; });
    const Fixup* best = nullptr;
    double bestD = 1e18;
    bool stale = false;
    for (; it != v.end() && it->x <= s.xAbs + 1.2f; ++it)
        if (fixupMatches(*it, s, input)) {
            if (it->kuid >= 0 && killerOff(it->kuid, *K)) { stale = true; continue; }
            const double d = std::fabs((double)s.xAbs - (double)it->x) / 1.2 + std::fabs((double)s.y - (double)it->y) / 4.0
                             + std::fabs((double)s.vy - (double)it->vy) / 1.0;
            if (d < bestD) { bestD = d; best = &*it; }
        }
    if (!best && stale) g_fixKillStale.fetch_add(1, std::memory_order_relaxed);
    return best;
}

inline thread_local bool t_fixKill = false, t_fixDelta = false;
inline thread_local float t_fixDy = 0.f, t_fixDvy = 0.f;
inline thread_local uint8_t t_fixG = 255;
inline void applyFixup(const State& s, int input, State& c, bool& dead,
                       bool deltasToo = true, const StepCtx* K = nullptr) {
    noteFixupCall(s);
    if (const Fixup* f = findKillRecord(s, input, K)) {
        (void)f;
        dead = true;
        t_fixKill = true;
        noteFixupFrame(s);
        ++g_fixupHits;
        return;
    }
    if (!deltasToo) return;
    if (const Fixup* f = findFixup(g_fixupDeltas, s, input)) {
        YSET(c.y) = s.y + f->dy;
        VYSET(c.vy) = s.vy + f->dvy;

        if (f->gAfter != 255) c.grounded = f->gAfter;
        if (f->dual) {
            c.y2 = s.y2 + f->dy2;
            c.vy2 = s.vy2 + f->dvy2;
            if (f->gAfter2 != 255) c.grounded2 = f->gAfter2;
        }
        dead = false;
        t_fixDelta = true; t_fixDy = f->dy; t_fixDvy = f->dvy; t_fixG = f->gAfter;
        noteFixupFrame(s);
        ++g_fixupHits;
        return;
    }
}

struct TrigBefore {
    bool valid = false;
    TouchMask trig{};
    int32_t trigT = 0;
    uint16_t fireB[kTouchBits] = {};
    double preY = 0.0;
};
inline thread_local TrigBefore t_trigBefore;

}
