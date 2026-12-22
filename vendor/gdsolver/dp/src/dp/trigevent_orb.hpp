#pragma once

#include <cmath>

#include "dp/trigevent.hpp"

namespace dp {
namespace gdtrig {

struct OrbRect { double cx = 0, cy = 0, w = 0, h = 0; double rot = 0, w0 = 0, h0 = 0; };
struct OrbPlayer { double x = 0, y = 0, vsize = 1.0; bool spider = false; bool valid = true; };

inline bool orbOverlap(const OrbRect& r, const OrbPlayer& p, bool obb = true, bool spiderBox = true, double halfOverride = 0.0) {
    if (!p.valid) return false;
    const double vs = p.vsize > 0.0 ? p.vsize : 1.0;
    const double half = halfOverride > 0.0 ? halfOverride * vs : (spiderBox && p.spider) ? 13.5 * vs : 15.0 * vs;
    bool hit = std::fabs(p.x - r.cx) <= half + r.w * 0.5 && std::fabs(p.y - r.cy) <= half + r.h * 0.5;
    const double m = std::fabs(std::fmod(std::fabs(r.rot), 90.0));
    if (hit && obb && r.w0 > 0.0 && m > 0.01 && std::fabs(m - 90.0) > 0.01) {
        const double th = r.rot * 3.14159265358979323846 / 180.0, co = std::cos(th), si = std::sin(th);
        const double hx = r.w0 * 0.5, hy = r.h0 * 0.5, dx = p.x - r.cx, dy = p.y - r.cy;
        const double axs[4][2] = {{1, 0}, {0, 1}, {co, si}, {-si, co}};
        for (const auto& a : axs) {
            const double ra = half * (std::fabs(a[0]) + std::fabs(a[1]));
            const double rb = hx * std::fabs(a[0] * co + a[1] * si) + hy * std::fabs(-a[0] * si + a[1] * co);
            if (std::fabs(dx * a[0] + dy * a[1]) > ra + rb) { hit = false; break; }
        }
    }
    return hit;
}

struct OrbInput {
    bool pushNow = false;
    bool armed = false;
    bool consumed = false;
    bool noContact = false;
    bool done = false;
    bool multi = false;
    bool contactPath = true;
};

struct OrbCall { bool fire = false; bool push = false; };

inline OrbCall orbDecide(const OrbRect& orb, const OrbPlayer& prevRow, const OrbPlayer& curRow, const OrbInput& in, bool obb = true, bool spiderBox = true, double halfOverride = 0.0) {
    OrbCall c;
    if (in.done && !in.multi) return c;
    const bool hPush = in.pushNow && orbOverlap(orb, prevRow, obb, spiderBox, halfOverride);
    const bool hContact = in.contactPath && in.armed && !in.consumed && !in.noContact && orbOverlap(orb, curRow, obb, spiderBox, halfOverride);
    c.fire = hPush || hContact;
    c.push = hPush;
    return c;
}

inline Event orbEvent(long long step, int uid, bool push) {
    Event e;
    e.kind = kEvOrb; e.step = step; e.uid = uid; e.group = -1; e.on = false; e.late = push;
    return e;
}

}
}
