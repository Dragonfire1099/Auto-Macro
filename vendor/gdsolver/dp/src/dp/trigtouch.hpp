#pragma once

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace dp {
namespace gdtouch {

struct TouchDecider {
    std::set<int> touchUids;
    std::set<int> multi;
    bool onceOnly = false;
    std::set<int> prev;
    std::set<int> calledEver;

    void startAttempt() { prev.clear(); calledEver.clear(); }

    std::vector<int> step(const std::vector<std::pair<int, int>>& fired) {
        std::set<int> now;
        std::vector<int> order;
        for (const auto& f : fired) {
            const int ty = f.first % 1000;
            if ((ty == 0x14 || ty == 0x2d) && touchUids.count(f.second) && now.insert(f.second).second) order.push_back(f.second);
        }
        std::vector<int> calls;
        for (int u : order) {
            if (prev.count(u)) continue;
            if (onceOnly && !multi.count(u) && calledEver.count(u)) continue;
            calls.push_back(u);
            calledEver.insert(u);
        }
        prev = now;
        return calls;
    }
};

struct TapDef {
    int target = 0;
    int thold = 0;
    int ttog = 0;
};
struct TapEvent {
    int uid, target;
    bool on;
};
struct TapDecider {
    std::map<int, TapDef> taps;
    std::map<int, long long> armedAt;
    std::map<int, long long> stopTick;

    void startAttempt() { armedAt.clear(); stopTick.clear(); }
    void crossed(int uid, long long tick) { if (taps.count(uid) && !armedAt.count(uid)) armedAt[uid] = tick; }
    void stopAt(int uid, long long tick) { if (!stopTick.count(uid)) stopTick[uid] = tick; }

    std::vector<TapEvent> step(long long tick, int edge) const {
        std::vector<TapEvent> out;
        if (edge == 0) return out;
        for (const auto& kv : armedAt) {
            if (kv.second >= tick) continue;
            const auto st = stopTick.find(kv.first);
            if (st != stopTick.end() && tick > st->second) continue;
            const TapDef& d = taps.at(kv.first);
            const bool pressOn = d.ttog == 1;
            if (edge == 1) out.push_back({kv.first, d.target, pressOn});
            else if (d.thold) out.push_back({kv.first, d.target, !pressOn});
        }
        return out;
    }
};

}
}
