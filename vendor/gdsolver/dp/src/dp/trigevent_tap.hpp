#pragma once

#include <vector>

#include "dp/trigevent.hpp"
#include "dp/trigtouch.hpp"

namespace dp {
namespace gdtrig {

inline std::vector<Event> tapEvents(const gdtouch::TapDecider& d, long long tick, int edge) {
    std::vector<Event> out;
    for (const gdtouch::TapEvent& e : d.step(tick, edge)) {
        Event ev;
        ev.kind = kEvTap; ev.step = tick + 1; ev.uid = e.uid; ev.group = e.target; ev.on = e.on; ev.late = false;
        out.push_back(ev);
    }
    return out;
}

inline int buttonEdge(int prevHeld, int curHeld) { return (curHeld && !prevHeld) ? 1 : (!curHeld && prevHeld) ? 2 : 0; }

}
}
