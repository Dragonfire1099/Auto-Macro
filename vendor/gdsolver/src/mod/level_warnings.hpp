#pragma once

#include "mod/tickrate.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "object_types.gen.hpp"

namespace levelwarn {

enum : uint32_t {

    kSidewaysTeleport = 1u << 0,

    kOrbPush = 1u << 1,

    kTeleportSeveralExits = 1u << 2,

    kTeleportTrigger = 1u << 3,

    kGravityTrigger = 1u << 4,

    kGravityPortals = 1u << 5,

    kAttemptDependent = 1u << 6,
    kPlatformer = 1u << 7,

    kTwoPlayer = 1u << 8,

    kFollowNotRun = 1u << 9,

    kFollowSlots = 1u << 10,
};

inline const char* const kUnmodelledShort[] = {
    "teleports that move you back",
    "teleport orbs that push you",
    "teleports with several exits",
    "some teleport triggers",
    "some gravity triggers",
    "too many gravity portals",
    "triggers that count attempts",
    "platformer mode",
    "two-player mode",
    "some follow triggers",
    "more than two follow triggers at once",
};

inline const char* const kUnmodelledNames[] = {
    "teleports that move you back",
    "teleport orbs that push you",
    "teleports with several exits",
    "teleport triggers keeping an offset or set off by an item, a collision, a touch or an event no pad or orb raises",
    "gravity triggers for player 2 or set off by an item, a delayed spawn or an event no pad or orb raises",
    "too many gravity portals",
    "triggers that count attempts",
    "platformer mode",
    "two-player mode",
    "delayed, touch- or spawn-started follow triggers",
    "more than two follow triggers at once",
};

struct NewerObject {
    int id;
    int version;
};
inline constexpr NewerObject kNewer[] = {
    {371, 21}, {372, 21}, {709, 21}, {745, 20}, {747, 20}, {901, 20}, {1022, 20}, {1049, 20},
    {1268, 20}, {1330, 21}, {1331, 21}, {1332, 21}, {1333, 21}, {1338, 21}, {1339, 21}, {1341, 21},
    {1342, 21}, {1344, 21}, {1345, 21}, {1346, 21}, {1347, 21}, {1594, 21}, {1595, 21}, {1611, 21},
    {1616, 21}, {1704, 21}, {1717, 21}, {1718, 21}, {1723, 21}, {1724, 21}, {1743, 21}, {1744, 21},
    {1745, 22}, {1746, 21}, {1747, 21}, {1748, 21}, {1749, 21}, {1750, 21}, {1751, 21}, {1755, 21},
    {1811, 21}, {1812, 21}, {1813, 21}, {1814, 21}, {1815, 21}, {1816, 21}, {1817, 21}, {1829, 21},
    {1859, 21}, {1906, 21}, {1907, 21}, {1912, 22}, {1913, 22}, {1914, 22}, {1916, 22}, {1917, 22},
    {1931, 22}, {1932, 22}, {1933, 22}, {1935, 22}, {2015, 22}, {2062, 22}, {2066, 22}, {2067, 22},
    {2068, 22}, {2069, 22}, {2866, 22}, {2899, 22}, {2900, 22}, {2901, 22}, {2902, 22}, {2925, 22},
    {2926, 22}, {3004, 22}, {3005, 22}, {3006, 22}, {3007, 22}, {3008, 22}, {3011, 22}, {3012, 22},
    {3013, 22}, {3016, 22}, {3017, 22}, {3018, 22}, {3019, 22}, {3022, 22}, {3023, 22}, {3024, 22},
    {3027, 22}, {3033, 22}, {3600, 22}, {3604, 22}, {3607, 22}, {3609, 22}, {3614, 22}, {3615, 22},
    {3617, 22}, {3618, 22}, {3619, 22}, {3620, 22}, {3640, 22}, {3641, 22}, {3643, 22}, {3645, 22},
    {3655, 22}, {3660, 22}, {3661, 22}};

inline const NewerObject* findNewer(int id) {
    const auto* it = std::lower_bound(std::begin(kNewer), std::end(kNewer), id,
                                      [](const NewerObject& o, int v) { return o.id < v; });
    return (it != std::end(kNewer) && it->id == id) ? it : nullptr;
}

inline bool isNewer(int id) { return findNewer(id) != nullptr; }

struct Findings {
    uint32_t unmodelled = 0;
    bool newer = false;
    int newest = 0;
    std::unordered_map<int, int> newerCount;

    bool attemptShown = false;

    bool attemptKeeps = false;
};

inline std::string_view field(std::string_view kv, std::string_view key) {
    size_t p = 0;
    while (p < kv.size()) {
        const size_t c1 = kv.find(',', p);
        if (c1 == std::string_view::npos) break;
        const size_t c2 = kv.find(',', c1 + 1);
        const size_t e = (c2 == std::string_view::npos) ? kv.size() : c2;
        if (kv.substr(p, c1 - p) == key) return kv.substr(c1 + 1, e - c1 - 1);
        if (c2 == std::string_view::npos) break;
        p = c2 + 1;
    }
    return {};
}

inline bool isOn(std::string_view v) { return !v.empty() && v != "0"; }
inline int toInt(std::string_view v) { return v.empty() ? 0 : std::atoi(std::string(v).c_str()); }
inline double toNum(std::string_view v) { return v.empty() ? 0.0 : std::atof(std::string(v).c_str()); }

template <class F>
inline void forEachObject(std::string_view all, F&& f) {
    size_t pos = all.find(';');
    while (pos != std::string_view::npos) {
        const size_t end = all.find(';', pos + 1);
        const auto obj = all.substr(pos + 1, end == std::string_view::npos
                                                 ? std::string_view::npos : end - pos - 1);
        if (!obj.empty()) f(obj);
        pos = end;
    }
}

struct GravPortal {
    double x;
    double hw;
};

inline double gravPortalHalfWidth(std::string_view obj, int id) {
    auto scale = [&](std::string_view axisKey) {
        double s = 0.0;
        bool given = false;
        for (std::string_view k : {std::string_view("32"), axisKey}) {
            const auto v = field(obj, k);
            if (v.empty()) continue;
            s = std::max(s, std::fabs(toNum(v)));
            given = true;
        }
        return given ? s : 1.0;
    };
    const bool toggle = id == 2926;
    const double w = (toggle ? 23.75 : 25.0) * scale("128"), h = (toggle ? 75.5 : 75.0) * scale("129");
    double c = 0.0, s = 0.0;
    bool turned = false;
    for (std::string_view k : {"6", "131", "132"}) {
        const auto v = field(obj, k);
        if (v.empty()) continue;
        const double a = toNum(v) * 3.14159265358979 / 180.0;
        c = std::max(c, std::fabs(std::cos(a)));
        s = std::max(s, std::fabs(std::sin(a)));
        turned = true;
    }
    if (!turned) c = 1.0;
    return 0.5 * (w * c + h * s);
}

inline bool gravityPortalsRefused(std::vector<GravPortal> g, bool reversal) {
    constexpr size_t kBits = 128;
    constexpr double kGap = 120.0;
    constexpr double kSlack = 2.0;
    if (g.size() <= kBits) return false;
    if (reversal) return true;
    std::sort(g.begin(), g.end(), [](const GravPortal& a, const GravPortal& b) { return a.x < b.x; });
    const size_t n = g.size();
    auto firstAt = [&](double x) {
        return (size_t)(std::lower_bound(g.begin(), g.end(), x,
                                         [](const GravPortal& p, double v) { return p.x < v; })
                        - g.begin());
    };

    std::vector<double> hiMin(n + 1, std::numeric_limits<double>::infinity());
    for (size_t k = n; k-- > 0;) hiMin[k] = std::min(hiMin[k + 1], g[k].x - g[k].hw);
    for (const GravPortal& a : g) {

        const size_t lo = firstAt(a.x - kSlack);
        if (lo + kBits >= n) break;
        const size_t from = firstAt(g[lo + kBits].x - kSlack);
        if (hiMin[from] - (a.x + a.hw) < kGap + kSlack) return true;
    }
    return false;
}

inline double speedDx(int id) {
    switch (id) {
        case 200: return 251.16 / tickrate::kTicksPerSecond;
        case 202: return 1.6142578;
        case 203: return 468.0 / tickrate::kTicksPerSecond;
        case 1334: return 576.0 / tickrate::kTicksPerSecond;
        default: return 1.29825044;
    }
}

struct FollowRun {
    double x;
    double dur;
};
inline bool followSlotsShort(std::vector<FollowRun> runs, double dxMax) {
    constexpr int kSlots = 2;
    std::sort(runs.begin(), runs.end(),
              [](const FollowRun& a, const FollowRun& b) { return a.x < b.x; });
    double freeAt[kSlots];
    for (double& v : freeAt) v = -std::numeric_limits<double>::infinity();
    for (const FollowRun& r : runs) {
        int slot = -1;
        for (int s = 0; s < kSlots; ++s)
            if (freeAt[s] < r.x && (slot < 0 || freeAt[s] < freeAt[slot])) slot = s;
        if (slot < 0) return true;
        freeAt[slot] = r.x + r.dur * tickrate::kTicksPerSecond * dxMax;
    }
    return false;
}

inline constexpr int kLookOnly[] = {
    22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 55, 56, 57, 58, 59, 105, 744, 899, 900, 915,
    1006, 1007, 1520, 1585, 1612, 1613, 1818, 1819, 1913, 1915, 1934, 2016, 2903, 2904, 2905, 2907,
    2909, 2910, 2911, 2912, 2913, 2914, 2915, 2916, 2917, 2919, 2920, 2921, 2922, 2923, 2924, 2999,
    3009, 3010, 3014, 3015, 3020, 3021, 3029, 3030, 3031, 3602, 3603, 3605, 3606, 3608, 3612, 3613,
    3642, 3662};

template <class F>
inline void forEachListed(std::string_view list, F&& f, int step = 1) {
    size_t p = 0;
    for (int i = 0; !list.empty() && p <= list.size(); ++i) {
        const size_t d = list.find('.', p);
        if (i % step == 0)
            f(toInt(list.substr(p, d == std::string_view::npos ? std::string_view::npos : d - p)));
        if (d == std::string_view::npos) break;
        p = d + 1;
    }
}

inline bool attemptReachesPlay(std::string_view all, int sources = 3) {
    struct Obj {
        std::string_view kv;
        int id;
    };
    std::vector<Obj> objs;
    std::unordered_map<int, std::vector<int>> members;
    forEachObject(all, [&](std::string_view obj) {
        const auto id = field(obj, "1");
        if (id.empty()) return;
        const int j = (int)objs.size();
        objs.push_back({obj, toInt(id)});
        forEachListed(field(obj, "57"), [&](int g) { members[g].push_back(j); });
    });

    auto isTrigger = [](int id) {
        return objtypes::isTrigger(id) && id != 200 && id != 201 && id != 202 && id != 203 && id != 1334;
    };
    auto lookOnly = [](int id) { return std::binary_search(std::begin(kLookOnly), std::end(kLookOnly), id); };
    auto key = [](int kind, int n) { return ((uint64_t)(uint32_t)kind << 32) | (uint32_t)n; };
    constexpr int kItem = 1, kTimer = 2, kAttempts = 5;
    auto slot = [&](int n, std::string_view mode, auto&& f) {
        if (n <= 0) return;
        if (mode == "1") f(key(kItem, n));
        else if (mode == "2") f(key(kTimer, n));
        else if (mode.empty() || mode == "0") { f(key(kItem, n)); f(key(kTimer, n)); }
    };
    auto reads = [&](const Obj& o, auto&& f) {
        const int n = toInt(field(o.kv, "80"));
        switch (o.id) {
            case 3619: case 3620:
                for (const auto& [k, m] : {std::pair{"80", "476"}, std::pair{"95", "477"}}) {
                    const auto mode = field(o.kv, m);
                    if (mode == "5") f(key(kAttempts, 0));
                    else slot(toInt(field(o.kv, k)), mode, f);
                }
                break;
            case 1611: case 1811: case 1615: if (n > 0) f(key(kItem, n)); break;
            case 3614: case 3615: if (n > 0) f(key(kTimer, n)); break;
            default: break;
        }
    };
    auto writes = [&](const Obj& o, auto&& f) {
        const int n = toInt(field(o.kv, "80"));
        switch (o.id) {
            case 3619: slot(toInt(field(o.kv, "51")), field(o.kv, "478"), f); break;
            case 1817: if (n > 0) f(key(kItem, n)); break;
            case 3614: if (n > 0) f(key(kTimer, n)); break;
            default: break;
        }
    };

    std::unordered_set<uint64_t> written, tainted;
    std::vector<int> readers;
    for (int j = 0; j < (int)objs.size(); ++j) {
        const Obj& o = objs[j];
        writes(o, [&](uint64_t k) { written.insert(k); });
        const int n = toInt(field(o.kv, "80"));
        if (n > 0 && !isTrigger(o.id) && o.id != 1816 && o.id != 1615) written.insert(key(kItem, n));
        switch (o.id) {
            case 3619: case 3620: case 1611: case 1811: case 3614: case 3615: case 1615:
                readers.push_back(j);
                break;
            default: break;
        }
    }
    if (sources & 1) tainted.insert(key(kAttempts, 0));
    for (const Obj& o : objs) {
        if (o.id != 3641 || !(sources & 2)) continue;
        const int n = toInt(field(o.kv, "80"));
        if (n <= 0 || !isOn(field(o.kv, "491")) || isOn(field(o.kv, "492"))) continue;
        const uint64_t k = key(isOn(field(o.kv, "494")) ? kTimer : kItem, n);
        if (written.count(k)) tainted.insert(k);
    }

    std::vector<char> marked(objs.size(), 0);
    std::vector<int> work;
    auto mark = [&](int j) {
        if (!marked[j]) {
            marked[j] = 1;
            work.push_back(j);
        }
    };
    for (bool changed = true; changed;) {
        changed = false;
        for (int j : readers) {
            if (marked[j]) continue;
            bool hit = false;
            reads(objs[j], [&](uint64_t k) { hit = hit || tainted.count(k) != 0; });
            if (hit) mark(j);
        }
        while (!work.empty()) {
            const int j = work.back();
            work.pop_back();
            changed = true;
            const Obj& o = objs[j];
            writes(o, [&](uint64_t k) { tainted.insert(k); });
            if (o.id == 1615) continue;
            if (o.id == 3641) {
                const int n = toInt(field(o.kv, "80"));
                if (n > 0 && isOn(field(o.kv, "491")))
                    tainted.insert(key(isOn(field(o.kv, "494")) ? kTimer : kItem, n));
                continue;
            }
            if (lookOnly(o.id)) continue;
            const bool count = o.id == 1611 || o.id == 1811;
            auto spawn = [&](int g) {
                if (g <= 0) return;
                const auto it = members.find(g);
                if (it == members.end()) return;
                for (int m : it->second)
                    if (isTrigger(objs[m].id) && (count || isOn(field(objs[m].kv, "62")))) mark(m);
            };
            bool spawner = true;
            switch (o.id) {
                case 1268: case 3614: case 3615: case 3604: case 1812: case 1815: case 1611: case 1811:
                    spawn(toInt(field(o.kv, "51")));
                    break;
                case 3620: case 1912: case 3609:
                    spawn(toInt(field(o.kv, "51")));
                    spawn(toInt(field(o.kv, "71")));
                    break;
                case 2068: forEachListed(field(o.kv, "152"), spawn, 2); break;
                case 3607: forEachListed(field(o.kv, "435"), spawn, 2); break;
                case 3619: case 1817: break;
                default: spawner = false; break;
            }
            bool acts = count;
            switch (o.id) {
                case 901: case 1346: case 2067: case 1347: case 1814: case 3016: case 3033: case 1049:
                case 1616: case 1595:
                    acts = true;
                    break;
                default: break;
            }
            if (acts) {
                const auto it = members.find(toInt(field(o.kv, "51")));
                if (it == members.end()) continue;
                for (int m : it->second) {
                    const Obj& in = objs[m];
                    if (isTrigger(in.id)) mark(m);
                    else if (!isOn(field(in.kv, "121")) && !objtypes::isDecoration(in.id)) return true;
                }
                continue;
            }
            if (!spawner) return true;
        }
    }
    return false;
}

inline std::vector<char> spawnChainReach(std::string_view all, bool throughDelay = false) {
    std::vector<std::string_view> objs;
    std::unordered_map<int, std::vector<int>> members;
    forEachObject(all, [&](std::string_view obj) {
        const int j = (int)objs.size();
        objs.push_back(obj);
        forEachListed(field(obj, "57"), [&](int g) { members[g].push_back(j); });
    });

    std::unordered_set<int> timerOff, timerCtlGroups;
    if (throughDelay)
        for (const auto o : objs) {
            const int id = toInt(field(o, "1"));
            if (id == 1616) {
                const int g = toInt(field(o, "51"));
                bool notRun = isOn(field(o, "535"));
                if (!notRun && toInt(field(o, "580")) != 0)
                    for (const auto a : objs) {
                        const int aid = toInt(field(a, "1"));
                        if (aid < 3006 || aid > 3010) continue;
                        const std::string_view gs = field(a, "57");
                        for (size_t x = 0; x <= gs.size() && !gs.empty();) { size_t y = gs.find('.', x); if (y == std::string_view::npos) y = gs.size(); if (toInt(gs.substr(x, y - x)) == g) notRun = true; x = y + 1; }
                    }
                if (notRun) timerCtlGroups.insert(g);
            }
            if (id == 3615 || id == 3617) timerOff.insert(toInt(field(o, "80")));
            else if (id == 3620 || id == 3619) {
                if (field(o, "476") == "2") timerOff.insert(toInt(field(o, "80")));
                if (field(o, "477") == "2") timerOff.insert(toInt(field(o, "95")));
                if (id == 3619 && field(o, "478") == "2") timerOff.insert(toInt(field(o, "51")));
            }
        }
    auto hop = [&](std::string_view o) {
        const int id = toInt(field(o, "1"));
        if (id == 3614 && throughDelay) {
            bool ctl = false;
            const std::string_view gs = field(o, "57");
            for (size_t a = 0; a <= gs.size() && !gs.empty();) { size_t b = gs.find('.', a); if (b == std::string_view::npos) b = gs.size(); if (timerCtlGroups.count(toInt(gs.substr(a, b - a)))) ctl = true; a = b + 1; }
            if (ctl) return 0;
            return (isOn(field(o, "474")) && !field(o, "470").empty() && !timerOff.count(toInt(field(o, "80")))) ? std::max(0, toInt(field(o, "51"))) : 0;
        }
        const bool spawner = id == 1268 || (id == 1049 && isOn(field(o, "56")));
        if (!spawner) return 0;
        if (id == 1268 && !throughDelay && (toNum(field(o, "63")) != 0.0 || isOn(field(o, "441")))) return 0;
        return std::max(0, toInt(field(o, "51")));
    };

    auto eventRoot = [&](std::string_view o) {
        if (toInt(field(o, "1")) != 3604 || isOn(field(o, "11"))) return 0;
        if (toInt(field(o, "447")) != 0 || toInt(field(o, "525")) != 0) return 0;
        bool any = false, all = true;
        forEachListed(field(o, "430"), [&](int e) {
            any = true;
            all = all && (e == 8 || e == 9 || (e >= 34 && e <= 49));
        });
        return (any && all) ? std::max(0, toInt(field(o, "51"))) : 0;
    };
    std::vector<char> reach(objs.size(), 0);
    std::vector<int> work;
    std::unordered_set<int> seen;
    for (const auto o : objs)
        if (!isOn(field(o, "62"))) {
            if (const int g = hop(o); g > 0 && seen.insert(g).second) work.push_back(g);
            if (const int g = eventRoot(o); g > 0 && seen.insert(g).second) work.push_back(g);
        }
    while (!work.empty()) {
        const int g = work.back();
        work.pop_back();
        const auto it = members.find(g);
        if (it == members.end()) continue;
        for (const int m : it->second) {
            reach[m] = 1;
            if (isOn(field(objs[m], "62")))
                if (const int g2 = hop(objs[m]); g2 > 0 && seen.insert(g2).second) work.push_back(g2);
        }
    }
    return reach;
}

inline std::vector<char> spawnChainReachDelayed(std::string_view all) {
    struct Ob {
        int id = 0, target = 0;
        double x = 0.0, delay = 0.0;
        bool spawned = false, ordered = false, touch = false, spawner = false, trig = false;
    };
    std::vector<Ob> ob;
    std::vector<double> stops;
    std::unordered_map<int, std::vector<int>> members;
    forEachObject(all, [&](std::string_view obj) {
        const int j = (int)ob.size();
        Ob o;
        o.id = toInt(field(obj, "1"));
        o.x = toNum(field(obj, "2"));
        o.spawned = isOn(field(obj, "62"));
        o.touch = isOn(field(obj, "11"));
        o.target = std::max(0, toInt(field(obj, "51")));
        o.trig = objtypes::isTrigger(o.id);
        o.spawner = o.id == 1268 || (o.id == 1049 && isOn(field(obj, "56")));
        if (o.id == 1268) { o.delay = std::max(0.0, toNum(field(obj, "63"))); o.ordered = isOn(field(obj, "441")); }
        switch (o.id) {
            case 200: case 201: case 202: case 203: case 1334: case 747: stops.push_back(o.x); break;
            case 1935: if (!o.spawned && !o.touch) stops.push_back(o.x); break;
            case 3022: if (!o.spawned && !o.touch && !isOn(field(obj, "352"))) stops.push_back(o.x); break;
            default: break;
        }
        ob.push_back(o);
        forEachListed(field(obj, "57"), [&](int g) { members[g].push_back(j); });
    });
    auto refused = [&](double rootX, double delayS) {
        const double lag = std::max(0.0, std::ceil(delayS * tickrate::kTicksPerSecond - 1e-9) - 1.0);
        const double to = rootX + lag * (576.0 / tickrate::kTicksPerSecond) + 60.0;
        for (const double s : stops) if (s > rootX - 60.0 && s <= to) return true;
        return false;
    };
    std::vector<char> reach(ob.size(), 0);
    struct Item { int group; double delayS; bool ordered; };
    std::vector<Item> stack;
    for (const Ob& root : ob) {
        if (root.spawned || root.touch || !root.spawner || root.target <= 0) continue;
        stack.assign(1, Item{root.target, root.delay, root.ordered});
        int guard = 0;
        while (!stack.empty() && guard++ < 4096) {
            const Item it = stack.back();
            stack.pop_back();
            const auto gi = members.find(it.group);
            if (gi == members.end()) continue;
            double xFirst = 1e18;
            if (it.ordered)
                for (const int m : gi->second)
                    if (ob[(size_t)m].spawned && ob[(size_t)m].trig) xFirst = std::min(xFirst, ob[(size_t)m].x);
            for (const int m : gi->second) {
                const Ob& o = ob[(size_t)m];
                const double d = it.delayS + ((it.ordered && xFirst < 1e17) ? std::max(0.0, (o.x - xFirst) / 311.5801086425781) : 0.0);
                if (!reach[(size_t)m] && (d <= 0.0 || !refused(root.x, d))) reach[(size_t)m] = 1;
                if (o.spawned && !o.touch && o.spawner && o.target > 0) stack.push_back({o.target, d + o.delay, o.ordered});
            }
        }
    }
    return reach;
}

inline std::unordered_set<int> targetedGroups(std::string_view all) {
    std::unordered_set<int> t;
    forEachObject(all, [&](std::string_view obj) {
        const int oid = toInt(field(obj, "1"));
        if (oid == 1006 || oid == 1007 || oid == 1616 || (oid == 1049 && !isOn(field(obj, "56")))) return;
        for (const char* key : {"51", "71", "152", "435", "442"})
            forEachListed(field(obj, key), [&](int g) { if (g > 0) t.insert(g); });
    });
    return t;
}

inline std::unordered_set<int> groupsWithBody(std::string_view all) {
    std::unordered_set<int> has;
    forEachObject(all, [&](std::string_view obj) {
        const int id = toInt(field(obj, "1"));
        if (isOn(field(obj, "121")) || objtypes::isDecoration(id)
            || id == 1816
            || (objtypes::isTrigger(id) && id != 200 && id != 201 && id != 202 && id != 203 && id != 1334))
            return;
        forEachListed(field(obj, "57"), [&](int g) { has.insert(g); });
    });
    return has;
}

inline Findings scan(std::string_view all, bool platformer) {
    Findings r;
    if (platformer) r.unmodelled |= kPlatformer;
    const std::string_view head = all.substr(0, all.find(';'));
    if (field(head, "kA10") == "1") r.unmodelled |= kTwoPlayer;
    struct Portal { double x; int group; bool keepX; bool spawnedOnly = false; std::vector<int> own; };
    std::vector<Portal> portals;
    std::vector<GravPortal> gravity;
    bool reversal = false;
    std::vector<FollowRun> follows;

    std::vector<std::pair<int, FollowRun>> followCand;
    std::vector<int> unrunFollowGroups;
    bool attempts = false;

    std::vector<int> spawnedTp, spawnedGrav;
    std::vector<std::vector<int>> spawnedGravGroups;
    std::vector<std::vector<int>> spawnedTpGroups;
    bool gravP2 = false, dualPortal = false;
    int idx = -1;
    double dxMax = speedDx(201);
    {
        static constexpr int kStartSpeed[] = {201, 200, 202, 203, 1334};
        const int s = toInt(field(head, "kA4"));
        if (s >= 0 && s < 5) dxMax = std::max(dxMax, speedDx(kStartSpeed[s]));
    }
    forEachObject(all, [&](std::string_view obj) {
        ++idx;
        const int id = toInt(field(obj, "1"));
        if (id == 286) dualPortal = true;
        if (const auto* n = findNewer(id)) {
            r.newer = true;
            r.newest = std::max(r.newest, n->version);
            ++r.newerCount[id];
        }

        if (!reversal && isOn(field(obj, "117")) && !isOn(field(obj, "121"))) reversal = true;
        switch (id) {

            case 10: case 11: case 2926:
                if (!isOn(field(obj, "121")))
                    gravity.push_back({toNum(field(obj, "2")), gravPortalHalfWidth(obj, id)});
                break;
            case 747: case 2902:

                if (isOn(field(obj, "121"))) break;
                if (id == 2902) {
                    const int g = toInt(field(obj, "51"));
                    if (g > 0) portals.push_back({toNum(field(obj, "2")), g, isOn(field(obj, "352"))});
                }
                break;
            case 3027: {

                if (isOn(field(obj, "121"))) break;
                const int g = toInt(field(obj, "51"));
                if (g > 0) portals.push_back({toNum(field(obj, "2")), g, true});
                break;
            }
            case 3022: {

                if (isOn(field(obj, "351"))) r.unmodelled |= kTeleportTrigger;
                else if (isOn(field(obj, "62")) && !isOn(field(obj, "11"))) {
                    spawnedTp.push_back(idx);
                    std::vector<int> gs;
                    forEachListed(field(obj, "57"), [&](int g) { gs.push_back(g); });
                    spawnedTpGroups.push_back(std::move(gs));
                }
                const int g = toInt(field(obj, "51"));
                if (g > 0) {
                    Portal p{toNum(field(obj, "2")), g, isOn(field(obj, "352"))};
                    if (isOn(field(obj, "62")) && !isOn(field(obj, "11"))) {
                        p.spawnedOnly = true;
                        forEachListed(field(obj, "57"), [&](int og) { p.own.push_back(og); });
                    }
                    portals.push_back(std::move(p));
                }
                break;
            }
            case 200: case 201: case 202: case 203: case 1334:
                dxMax = std::max(dxMax, speedDx(id));
                break;
            case 1814:
                if (toInt(field(obj, "51")) <= 0) break;
                if (isOn(field(obj, "91")) || isOn(field(obj, "11")) || isOn(field(obj, "62"))) {

                    unrunFollowGroups.push_back(toInt(field(obj, "51")));
                } else {
                    const auto speed = field(obj, "90");
                    const auto dur = field(obj, "10");
                    if (speed.empty() || toNum(speed) > 0.0)
                        followCand.push_back({toInt(field(obj, "51")),
                                              {toNum(field(obj, "2")),
                                               dur.empty() ? std::numeric_limits<double>::infinity()
                                                           : toNum(dur)}});
                }
                break;
            case 2066:

                if (isOn(field(obj, "200"))) {
                    if (isOn(field(obj, "11")) || isOn(field(obj, "62"))) gravP2 = true;
                } else if (isOn(field(obj, "62")) && !isOn(field(obj, "11"))) {
                    spawnedGrav.push_back(idx);
                    std::vector<int> gs;
                    forEachListed(field(obj, "57"), [&](int g) { gs.push_back(g); });
                    spawnedGravGroups.push_back(std::move(gs));
                }
                break;

            case 3641: attempts = true; break;
            case 3619: case 3620:
                if (field(obj, "476") == "5" || field(obj, "477") == "5") attempts = true;
                break;
            default: break;
        }
    });
    if (attempts) {
        if (attemptReachesPlay(all)) {
            r.unmodelled |= kAttemptDependent;
            r.attemptKeeps = attemptReachesPlay(all, 2);
        } else r.attemptShown = true;
    }
    if (!spawnedTp.empty() || !spawnedGrav.empty()) {
        const std::vector<char> reach = spawnChainReach(all);

        std::unordered_set<int> named = targetedGroups(all);
        if (!spawnedTp.empty()) {

            const std::vector<char> reachTp = spawnChainReach(all, true);
            for (size_t k = 0; k < spawnedTp.size(); ++k) {
                if (reachTp[(size_t)spawnedTp[k]]) continue;
                bool fired = false;
                for (const int g : spawnedTpGroups[k]) fired = fired || named.count(g) != 0;
                if (fired) r.unmodelled |= kTeleportTrigger;
            }
        }

        std::vector<char> reachD;
        for (size_t k = 0; k < spawnedGrav.size(); ++k) {
            if (reach[(size_t)spawnedGrav[k]]) continue;
            if (reachD.empty()) reachD = spawnChainReachDelayed(all);
            if (reachD[(size_t)spawnedGrav[k]]) continue;
            bool fired = false;
            for (const int g : spawnedGravGroups[k]) fired = fired || named.count(g) != 0;
            if (fired) r.unmodelled |= kGravityTrigger;
        }
    }

    if (gravP2 && (dualPortal || (r.unmodelled & kTwoPlayer))) r.unmodelled |= kGravityTrigger;
    if (gravityPortalsRefused(std::move(gravity), reversal)) r.unmodelled |= kGravityPortals;

    if (!followCand.empty() || !unrunFollowGroups.empty()) {
        const std::unordered_set<int> bodyGroups = groupsWithBody(all);
        for (const auto& c : followCand)
            if (bodyGroups.count(c.first)) follows.push_back(c.second);
        if (followSlotsShort(std::move(follows), dxMax)) r.unmodelled |= kFollowSlots;
        for (const int g : unrunFollowGroups)
            if (bodyGroups.count(g)) {
                r.unmodelled |= kFollowNotRun;
                break;
            }
    }
    if (portals.empty()) return r;

    struct Exits { int n = 0; bool same = true, moves = false; std::string sig; };
    std::unordered_map<int, Exits> exits;
    for (const auto& p : portals) exits.emplace(p.group, Exits{});
    std::unordered_set<int> movedGroups;
    forEachObject(all, [&](std::string_view obj) {
        const int id = toInt(field(obj, "1"));
        if (!objtypes::isTrigger(id) || id == 1268 || id == 1049 || id == 3022 || id == 3604 || id == 1595) return;
        for (const char* key : {"51", "71"})
            forEachListed(field(obj, key), [&](int g) { if (g > 0) movedGroups.insert(g); });
    });
    forEachObject(all, [&](std::string_view obj) {
        const auto groups = field(obj, "57");
        if (groups.empty()) return;
        std::string sig;
        bool movesIt = false;
        for (std::string_view part : {field(obj, "2"), field(obj, "3"), field(obj, "6"), field(obj, "4"), field(obj, "5")}) { sig += part; sig += '|'; }
        forEachListed(groups, [&](int g) { movesIt = movesIt || movedGroups.count(g) != 0; });
        forEachListed(groups, [&](int g) {
            const auto it = exits.find(g);
            if (it == exits.end()) return;
            Exits& e = it->second;
            if (e.n++ == 0) e.sig = sig;
            else if (e.sig != sig) e.same = false;
            e.moves = e.moves || movesIt;
        });
    });
    std::unordered_set<int> named;
    for (const auto& p : portals) {
        const Exits& e = exits[p.group];
        if (e.n <= 1) continue;
        if (e.same && !e.moves) continue;
        if (p.spawnedOnly) {
            if (named.empty()) named = targetedGroups(all);
            bool fired = false;
            for (const int g : p.own) fired = fired || named.count(g) != 0;
            if (!fired) continue;
        }
        r.unmodelled |= kTeleportSeveralExits;
    }
    return r;
}

inline std::string describeAll(uint32_t bits) {
    std::string s;
    for (size_t i = 0; i < sizeof(kUnmodelledNames) / sizeof(kUnmodelledNames[0]); ++i)
        if (bits & (1u << i)) s += (s.empty() ? "" : "; ") + std::string(kUnmodelledNames[i]);
    return s.empty() ? "none" : s;
}

inline std::string versionName(int v) {
    return v > 0 ? std::to_string(v / 10) + "." + std::to_string(v % 10) : std::string();
}

inline std::string newerSummary(const Findings& f, size_t most = 12) {
    std::vector<std::pair<int, int>> v(f.newerCount.begin(), f.newerCount.end());
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    std::string s;
    for (size_t i = 0; i < v.size() && i < most; ++i)
        s += (i ? ", " : "") + std::to_string(v[i].first) + " x" + std::to_string(v[i].second);
    if (v.size() > most) s += ", +" + std::to_string(v.size() - most) + " more kinds";
    return s.empty() ? "none" : s;
}

inline std::string describe(uint32_t bits) {
    static_assert(sizeof(kUnmodelledShort) == sizeof(kUnmodelledNames), "one short phrase per bit");
    std::vector<const char*> names;
    for (size_t i = 0; i < sizeof(kUnmodelledShort) / sizeof(kUnmodelledShort[0]); ++i)
        if (bits & (1u << i)) names.push_back(kUnmodelledShort[i]);
    std::string s;
    const size_t shown = names.size() > 2 ? 2 : names.size();
    for (size_t i = 0; i < shown; ++i) {
        if (i) s += (i + 1 == names.size()) ? " and " : ", ";
        s += names[i];
    }
    if (names.size() > shown) s += " and " + std::to_string(names.size() - shown) + " more";
    return s;
}

}
