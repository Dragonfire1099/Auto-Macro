#pragma once

#include <set>
#include <vector>
#include "dp/trigevent.hpp"

namespace dp {
namespace gdtrig {

struct TouchEventRules {
    std::set<int> multi;
    bool onceOnly = false;
};

inline std::vector<Event> touchEvents(long long callTick, const std::set<int>& prev, const std::vector<int>& cur,
                                      const TouchEventRules& rules, std::set<int>& calledEver) {
    std::vector<Event> out;
    std::set<int> seen;
    for (int u : cur) {
        if (!seen.insert(u).second) continue;
        if (prev.count(u)) continue;
        if (rules.onceOnly && !rules.multi.count(u) && calledEver.count(u)) continue;
        Event e;
        e.kind = kEvTouch;
        e.step = callTick + 1;
        e.uid = u;
        out.push_back(e);
        calledEver.insert(u);
    }
    return out;
}

inline std::vector<Event> touchEventsFromLatch(uint64_t parentBits, uint64_t curBits, const uint16_t* fireB, const std::vector<int>& boxUid) {
    std::vector<Event> out;
    const uint64_t fresh = curBits & ~parentBits;
    for (size_t b = 0; b < boxUid.size() && b < 64; ++b) {
        if (!((fresh >> b) & 1ull) || boxUid[b] < 0) continue;
        Event e;
        e.kind = kEvTouch;
        e.step = (long long)fireB[b] + 1;
        e.uid = boxUid[b];
        out.push_back(e);
    }
    return out;
}

}
}
