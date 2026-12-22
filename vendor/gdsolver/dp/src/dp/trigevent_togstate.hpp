#pragma once
#include "dp/tickrate.hpp"
#include <atomic>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "dp/trigevent_orb.hpp"
#include "dp/trigevent_world.hpp"

namespace dp {

struct ButtonEdges { int press = 0, release = 0; };

inline int tapEdgeOf(const ButtonEdges& e, int by, bool hold) { return (e.press & by) ? 1 : (hold && (e.release & by)) ? 2 : 0; }

namespace gdtrig {

inline int g_togTrace = 0;

struct TogTap { int uid = 0, idx = 0, target = 0, thold = 0, ttog = 0; double cx = 0.0, stopCx = 1e300; bool chain = false; int slot = -1, cap = 255; bool perPress = false; int sat = 0; bool narrow = false; bool countForm = false; int by = 1; };

struct TapMove { int tapUid = 0; double dx = 0, dy = 0, dur = 0, rate = 2.0; int kind = 0; std::vector<int> uids; };
inline std::vector<TapMove> g_tapMoves;

struct CountForm { int tapUid = 0, slot = -1, thresh = 0; std::vector<TapMove> moves; std::vector<int> onUids, offUids; };
inline std::vector<CountForm> g_countForms;

inline double countFormShare(const TapMove& m, int steps) {
    if (steps <= 0) return 0.0;
    const int D = (int)std::lround(m.dur * kTicksPerSecond);
    if (D <= 0) return 1.0;
    return (double)eased((float)std::min(1.0, (double)(steps - 1) / (double)D), m.kind, (float)m.rate);
}

inline int countFormMoveLat() { static const int v = [] { const char* e = std::getenv("DP_TAPFORMLAT"); return e ? std::atoi(e) : 1; }(); return v; }
inline int countFormTogLat() { static const int v = [] { const char* e = std::getenv("DP_TAPFORMTOG"); return e ? std::atoi(e) : 1; }(); return v; }

inline std::atomic<long long> g_tapMoveApplied{0}, g_tapMoveUnsound{0};
struct TogOrb { int uid = 0, idx = 0, target = 0; bool on = false; OrbRect r; bool multi = false; };
struct TogGate { int uid = 0; double cx = 0.0; std::vector<int> idx; };

struct TogObj { int uid = 0; std::vector<int> idx; };
struct TogTable {
    std::vector<int> groups;
    std::vector<uint8_t> initialOn;
    std::vector<TogTap> taps;
    std::vector<TogGate> gates;
    std::vector<TogOrb> orbs;
    std::vector<TogObj> objs;
    std::vector<int> tapMembers;
    std::vector<int> tapClean;
    const TogOrb* findOrb(int uid) const {
        const auto it = std::lower_bound(orbs.begin(), orbs.end(), uid, [](const TogOrb& o, int u) { return o.uid < u; });
        return (it != orbs.end() && it->uid == uid) ? &*it : nullptr;
    }
    bool empty() const { return taps.empty() && gates.empty(); }
};
inline TogTable g_togTable;
inline uint64_t g_togTableGen = 0;

struct TogChange { int uid = 0, group = 0; bool on = false; bool gate = false; bool fired = false; };

inline bool togGroupOn(const TogTable& T, const TogBits& tog, int i) { return (T.initialOn[(size_t)i] != 0) != tog.differs(i); }

inline void togOrbPushHits(const TogTable& T, const OrbPlayer& prevRow, bool pushNow, std::vector<int>& hits) {
    hits.clear();
    if (!pushNow) return;
    OrbInput in; in.pushNow = true; in.contactPath = false;
    for (const TogOrb& o : T.orbs)
        if (orbDecide(o.r, prevRow, prevRow, in, false, true).fire) hits.push_back(o.uid);
}

inline void togStep(const TogTable& T, TogBits& tog, uint64_t& xgate, double px, double kx, int prevHeld, int input, std::vector<TogChange>* out = nullptr, const std::vector<int>* orbHits = nullptr, const ButtonEdges* by = nullptr) {
    const int own = (input && !prevHeld) ? 1 : (!input && prevHeld) ? 2 : 0;
    if (by ? (by->press | by->release) : own) {
        for (const TogTap& t : T.taps) {
            const int edge = by ? tapEdgeOf(*by, t.by, t.thold != 0) : own;
            if (!edge) continue;
            if (!(px >= t.cx)) continue;
            if (px >= t.stopCx) continue;
            const bool pressOn = t.ttog == 1;
            bool on;
            if (edge == 1) on = pressOn;
            else if (t.thold) on = !pressOn;
            else continue;
            tog.set(t.idx, on, T.initialOn[(size_t)t.idx] != 0);
            if (out) { TogChange c; c.uid = t.uid; c.group = t.target; c.on = on; out->push_back(c); }
        }
    }

    if (orbHits)
        for (int u : *orbHits)
            if (const TogOrb* o = T.findOrb(u)) {
                tog.set(o->idx, o->on, T.initialOn[(size_t)o->idx] != 0);
                if (out) { TogChange c; c.uid = u; c.group = o->target; c.on = o->on; out->push_back(c); }
            }
    for (const TogGate& g : T.gates) {
        if (g.cx > kx) break;
        if (!(px < g.cx)) continue;
        bool fired = true;
        for (int i : g.idx) fired = fired && togGroupOn(T, tog, i);
        xgate = xgateAdd(xgate, g.uid, fired);
        if (out) { TogChange c; c.uid = g.uid; c.gate = true; c.fired = fired; out->push_back(c); }
    }
}

}
}
