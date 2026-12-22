#pragma once
#include "dp/tickrate.hpp"
#include "dp/reach.hpp"
#include "dp/groups.hpp"
#include "dp/guard_hit.hpp"
#include "dp/game_event.hpp"

namespace dp {

struct TouchTrig {
    double cx, cy, hw, hh;
    std::vector<TrigCtl> ctl;

    int uid = -1;

    int id = 0;
    int togOn = -1;

    bool countAct = false;

    std::vector<int> togOnUids;

    std::vector<int> spawnsRoots;
    TouchMask armBy{};

    struct TogEv {
        int uid;
        uint8_t on;
        double delay;
        int grp = 0;
    };
    std::vector<TogEv> togEv;

    std::vector<int> offUids;

    std::vector<TogEv> trigTog;

    bool activator = false;

    bool press = false;

    bool spawnRing = false;

    bool offSwitch = false;

    int item = 0;
    int count = -1;

    int cmode = 0;

    bool tap = false;
    uint8_t tapBy = 1;

    double tapCloseX = 1e18;

    int tapChan = 0, tapCloseChan = 0;
    double tapCloseY = 0.0;

    bool tapCloseTouch = false;
    double tapCloseHw = 0.0, tapCloseHh = 0.0;
    int tapCloseUid = -1;

    bool reachesCoin = false;

    std::vector<int> stops;
    double stopDelay = 0.0;

    int followIdx = -1;
    double followX0 = 0.0, followY0 = 0.0;

    const std::vector<DynSample>* recBox = nullptr;

    const std::vector<DynSample>* followRec = nullptr;

    int followYCmd = -1;
    double followYy0 = 0.0;

    bool obb = false;
    double obbHw = 0.0, obbHh = 0.0, obbRot = 0.0;

    struct OwnTog {
        int uid;
        double cx;
        uint8_t on;
        int autoIdx;
    };
    std::vector<OwnTog> ownTog;

    std::vector<int> reArmUids;
    std::vector<int> ringArm;
};

inline std::unordered_set<int> g_coinUids;

inline const std::vector<Obj>* g_touchFollowObjs = nullptr;

inline bool g_touchFollowRigid = false;

inline bool g_followTouchBox = false;

inline bool g_pickupTok = true;

inline bool g_touchRootTok = true;

inline bool g_timelineAlone = false;

inline bool g_gravLate = true;

inline bool g_uiObjects = true;
inline std::unordered_set<int> g_uiUids;
inline long long g_uiDropped = 0;

inline bool g_noActChain = false;
inline bool waitingActivator(int id) { return id == 3614 || id == 3615 || id == 3609 || id == 2068; }

inline std::unordered_map<int, int> g_itemGiver;

inline int g_fbForceBox = -1;
inline int g_fbForceTick = 0;

inline bool g_replayOn = false;

struct Collectible {
    double cx, cy, hw, hh;
    int item = 0;
    int uid = -1;
};
inline std::vector<Collectible> g_collect;

inline std::vector<TouchTrig> g_touch;

struct PressWin {
    double lo, hi;
    int bit;
};
inline std::vector<PressWin> g_pressWin;

inline TouchMask g_actMask{};

inline TouchMask g_touchOffMask{};

inline constexpr bool kDefAirPress = true;
inline bool g_airPress = kDefAirPress;

inline bool g_refAdopt = false;

inline bool g_refAdoptMem = false;

inline long long g_refAdoptT = -1;
inline std::string g_refAdoptFields;

inline std::unordered_map<int, std::vector<OnEvent>> boxOnEvents(
        const std::vector<TouchTrig>& touch) {
    std::unordered_map<int, std::vector<OnEvent>> out;
    for (size_t b = 0; b < touch.size() && b < (size_t)kTouchBits; ++b) {
        const TouchTrig& T = touch[b];

        if (T.tap || (T.count >= 0 && !T.countAct)) continue;
        for (const TouchTrig::TogEv& e : T.togEv) {
            OnEvent ev;
            ev.box = (int)b;
            ev.on = e.on;
            ev.delay = e.delay;
            out[e.uid].push_back(ev);
        }
    }
    return out;
}

inline std::vector<int> g_touchMoveTicks;

inline bool g_fireBCheck = false;
inline unsigned long long g_fireBNoTick = 0, g_fireBNoBit = 0, g_fireBTooEarly = 0;

inline void buildTouchMoveTicks() {
    g_touchMoveTicks.assign(g_touch.size(), 0);
    g_touchStops.assign(g_touch.size(), {});
    for (size_t b = 0; b < g_touch.size(); ++b) g_touchStops[b] = g_touch[b].stops;
    for (size_t b = 0; b < g_touch.size(); ++b) {
        double d = 0.0;

        for (const TrigCtl& c : g_touch[b].ctl)
            d = std::max(d, c.durTicks + (double)c.spawnLag);
        for (const TrigCtl& c : g_touch[b].ctl) d = std::max(d, c.lockTicks);

        for (const TouchTrig::TogEv& e : g_touch[b].togEv) d = std::max(d, e.delay);
        if (d <= 0.0) continue;
        g_touchMoveTicks[b] = (int)std::ceil(d) + 5 + 4;
    }
}

inline std::array<std::vector<TouchTrig>, 4> g_touchFrame;
inline const std::vector<TouchTrig>& touchFor(int f) {
    f &= 3;
    if (f == 0 || g_touch.empty()) return g_touch;
    auto& v = g_touchFrame[(size_t)f];
    if (v.empty()) {
        v = g_touch;
        for (TouchTrig& T : v) {
            T.ctl.clear();
            double u, w;
            toFrame(f, T.cx, T.cy, u, w);
            T.cx = u; T.cy = w;
            if (f & 1) std::swap(T.hw, T.hh);
        }
    }
    return v;
}

inline TouchMask g_trigReported{};

struct BandRow {
    long long t; int alive; float ylo, yhi, x;
    int capdrop = 0, merged = 0;
    std::string cls;
};
inline std::string g_bandPath;
inline std::vector<BandRow> g_bands;

inline TouchMask g_needTrig{};

inline bool g_needUnseen = false;
inline bool g_needDropPassed = false;

inline TouchMask g_needSkip{};

inline std::vector<int> g_needTrigUids;

inline bool g_portalObb = true;

struct TrigRow {

    std::string advp;
    int uid, id, target, center, touch, spawn;
    double cx, cy, w, h, dur, ox, oy;
    int ease = 0; double erate = 2.0;
    int lockx = 0, locky = 0;

    double grav = 1.0; int gravmod = 0;

    double deg = 0.0;
    int ord = 0, chan = 0, sord = 0, sordd = 0;
    int t360 = 0;

    int lockrot = 0;

    bool hasAngle = false;

    int togon = -1;

    int item = 0, item2 = 0, count = -1, actgrp = -1, cmode = -1;

    int thold = 0, ttog = 0;

    int tdual = 0, tplayer = 0;

    bool cmpCols = false;
    int i1mode = 0, i2mode = 0, res1 = 0, res2 = 0, res3 = -1;
    double mod1 = 0.0, mod2 = 0.0;

    std::vector<std::pair<int, int>> remap;

    int mvtgt = 0, mvaxis = 0, tmodctr = 0;

    double sdelay = 0.0;

    int sponly = 0;

    bool fyCols = false;
    double fySpeed = 0.0, fyDelay = 0.0, fyMax = 0.0;
    int fyOffset = 0;

    int lockcamx = 0, lockcamy = 0;

    std::vector<int> events;
    int evx1 = 0, evx2 = 0;

    int ctrObj = 0;
    bool ctrCol = false;

    double moveModX = 1.0, moveModY = 1.0;
};

inline bool g_spawnRemap = true;

inline double chainDelayS(const TrigRow& r) { return r.sdelay; }
inline constexpr double kLockForever = 1e7;
inline double lockWindowTicks(int lock, double dur) {
    if (!lock) return 0.0;

    return dur < 0.0 ? kLockForever : dur * kTicksPerSecond;
}

inline bool visualOnly(int id) { return id == 1006 || id == 1007; }

inline int remapGroup(const std::vector<std::pair<int, int>>& rm, int g) {
    for (const auto& p : rm)
        if (p.first == g) return p.second;
    return g;
}

inline std::vector<std::pair<int, int>> composeRemap(
        const std::vector<std::pair<int, int>>& own,
        const std::vector<std::pair<int, int>>& inherited) {
    if (own.empty()) return inherited;
    std::vector<std::pair<int, int>> out;
    for (const auto& p : own) out.push_back({p.first, remapGroup(inherited, p.second)});
    for (const auto& p : inherited) {
        bool shadowed = false;
        for (const auto& q : own) shadowed |= (q.first == p.first);
        if (!shadowed) out.push_back(p);
    }
    return out;
}

inline std::unordered_set<int> g_supplyMoverUids;
inline std::unordered_set<int> g_collChainUids;
inline bool loadTrigRows(const std::string& path,
                         std::unordered_map<int, TrigRow>& trig) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        TrigRow r{};
        const int n = std::sscanf(
            line.c_str(),
            "%d,%d,%lf,%lf,%lf,%lf,%d,%d,%d,%d,%lf,%lf,%lf,%d,%lf,%d,%d,"
            "%lf,%d,%lf,%d,%d,%d,%d,%d,%d",
            &r.uid, &r.id, &r.cx, &r.cy, &r.w, &r.h, &r.target, &r.center,
            &r.touch, &r.spawn, &r.dur, &r.ox, &r.oy, &r.ease, &r.erate,
            &r.lockx, &r.locky,
            &r.grav, &r.gravmod, &r.deg, &r.ord, &r.chan, &r.sord, &r.sordd,
            &r.t360, &r.lockrot);
        if (n < 13) continue;
        if (n < 15) { r.ease = 0; r.erate = 2.0; }

        r.hasAngle = (n >= 26);
        {

            size_t p = 0;
            int commas = 0;
            while (commas < 34 && (p = line.find(',', p)) != std::string::npos) {
                ++p;
                ++commas;
            }
            if (commas == 34 && p < line.size()) r.togon = std::atoi(line.c_str() + p);

            {
                auto field = [&](int k) -> int {
                    size_t q = 0;
                    for (int c = 0; c < k; ++c) {
                        q = line.find(',', q);
                        if (q == std::string::npos) return 0;
                        ++q;
                    }
                    return std::atoi(line.c_str() + q);
                };
                r.mvtgt = field(27);
                r.mvaxis = field(28);
                r.tmodctr = field(29);

                auto dfield = [&](int k) -> double {
                    size_t q = 0;
                    for (int c = 0; c < k; ++c) {
                        q = line.find(',', q);
                        if (q == std::string::npos) return 0.0;
                        ++q;
                    }
                    return std::atof(line.c_str() + q);
                };
                r.sdelay = dfield(26);
            }

            if (commas == 34 && (p = line.find(',', p)) != std::string::npos) {
                std::stringstream es(line.substr(p + 1));
                std::string ent;
                while (std::getline(es, ent, ';')) {
                    int a = 0, b = 0, c = 0, d = 0;
                    if (std::sscanf(ent.c_str(), "%d:%d:%d:%d", &a, &b, &c, &d) == 4
                        && a != 0 && c != 0)
                        r.remap.push_back({a, c});
                }
            }
        }
        {

            size_t q = 0;
            int cm = 0;
            while (cm < 36 && (q = line.find(',', q)) != std::string::npos) {
                ++q;
                ++cm;
            }
            if (cm == 36 && q < line.size()) {
                int it = 0, it2 = 0, cnt = -1, sub = 0, act = -1,
                    th = 0, tt = 0, td = 0, cmd = -1;
                int m1 = 0, m2 = 0, tm = 0, r1 = 0, r2 = 0, r3 = -1;
                double md1 = 0.0, md2 = 0.0;
                const int got = std::sscanf(
                    line.c_str() + q,
                    "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%lf,%lf,%d,%d,%d",
                    &it, &it2, &cnt, &sub, &act, &th, &tt, &td, &cmd,
                    &m1, &m2, &tm, &md1, &md2, &r1, &r2, &r3);
                if (got >= 5) {
                    r.item = it;
                    r.item2 = it2;
                    r.count = cnt;
                    r.actgrp = act;
                    r.cmode = cmd;
                }
                if (got >= 7) {
                    r.thold = th;
                    r.ttog = tt;
                }
                if (got >= 8) r.tdual = td;

                {
                    size_t s = 0;
                    int cs = 0;
                    while (cs < 58 && (s = line.find(',', s)) != std::string::npos) {
                        ++s;
                        ++cs;
                    }
                    if (cs == 58 && s < line.size()) r.sponly = std::atoi(line.c_str() + s);

                    if (cs == 58 && (s = line.find(',', s)) != std::string::npos) {
                        double sp = 0.0, de = 0.0, mx = 0.0;
                        int of = 0, lcx = 0, lcy = 0;
                        const int nf = std::sscanf(line.c_str() + s + 1, "%lf,%lf,%d,%lf,%d,%d", &sp, &de,
                                                   &of, &mx, &lcx, &lcy);
                        if (nf >= 4) {
                            r.fyCols = true;
                            r.fySpeed = sp;
                            r.fyDelay = de;
                            r.fyOffset = of;
                            r.fyMax = mx;
                        }

                        if (nf == 6) {
                            r.lockcamx = lcx;
                            r.lockcamy = lcy;

                            size_t e = s;
                            int ce = cs;
                            while (ce < 65 && (e = line.find(',', e)) != std::string::npos) {
                                ++e;
                                ++ce;
                            }
                            if (ce == 65 && e < line.size()) {
                                const size_t end = line.find(',', e);
                                const std::string evs = line.substr(e, end == std::string::npos ? std::string::npos
                                                                                                : end - e);
                                if (evs != "-")
                                    for (size_t p = 0; p < evs.size();) {
                                        const size_t q = evs.find(';', p);
                                        r.events.push_back(std::atoi(evs.c_str() + p));
                                        if (q == std::string::npos) break;
                                        p = q + 1;
                                    }
                                if (end != std::string::npos) {
                                    std::sscanf(line.c_str() + end + 1, "%d:%d", &r.evx1, &r.evx2);

                                    const size_t c = line.find(',', end + 1);
                                    if (c != std::string::npos && c + 1 < line.size()) {
                                        r.ctrObj = std::atoi(line.c_str() + c + 1);
                                        r.ctrCol = true;

                                        const size_t c2 = line.find(',', c + 1);
                                        if (c2 != std::string::npos && c2 + 1 < line.size()) {
                                            double mx = 1.0, my = 1.0;
                                            if (std::sscanf(line.c_str() + c2 + 1, "%lf,%lf", &mx, &my) == 2) {
                                                r.moveModX = mx;
                                                r.moveModY = my;

                                                const size_t c3 = line.find(',', c2 + 1);
                                                const size_t c4 = c3 == std::string::npos ? c3 : line.find(',', c3 + 1);
                                                if (c4 != std::string::npos && c4 + 1 < line.size()) {
                                                    r.advp = line.substr(c4 + 1);

                                                    if (const size_t c5 = r.advp.find(','); c5 != std::string::npos) { r.tplayer = std::atoi(r.advp.c_str() + c5 + 1); r.advp.resize(c5); }
                                                    while (!r.advp.empty() && (r.advp.back() == '\r' || r.advp.back() == '\n' || r.advp.back() == '|')) r.advp.pop_back();
                                                    if (r.advp == "-") r.advp.clear();
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                if (got >= 17) {
                    r.cmpCols = true;
                    r.i1mode = m1;
                    r.i2mode = m2;
                    r.mod1 = md1;
                    r.mod2 = md2;
                    r.res1 = r1;
                    r.res2 = r2;
                    r.res3 = r3;
                }
            }
        }

        if (r.id == 901 && r.lockcamx && !r.lockx) {
            r.lockx = 1;
        }
        trig[r.uid] = r;
    }
    return true;
}

struct TrigRowsCache {
    bool valid = false;
    std::string path, bytes;
    std::unordered_map<int, TrigRow> rows;
};

inline TrigRowsCache g_trigRowsCache;
inline const std::unordered_map<int, TrigRow>* trigRowsCached(const std::string& path) {
    TrigRowsCache& c = g_trigRowsCache;
    std::string bytes;
    if (!readFileBytes(path, bytes)) return nullptr;
    if (!(c.valid && c.path == path && c.bytes == bytes)) {
        c = TrigRowsCache{};
        if (!loadTrigRows(path, c.rows)) return nullptr;
        c.valid = true;
        c.path = path;
        c.bytes = std::move(bytes);
    }
    return &c.rows;
}

struct GroupMembersCache {
    bool valid = false;
    std::string path, bytes;
    std::unordered_map<int, std::vector<int>> byGroup;
};
inline GroupMembersCache g_groupMembersCache;
inline const std::unordered_map<int, std::vector<int>>* groupMembersCached(
        const std::string& path) {
    GroupMembersCache& c = g_groupMembersCache;
    std::string bytes;
    if (!readFileBytes(path, bytes)) return nullptr;
    if (!(c.valid && c.path == path && c.bytes == bytes)) {
        c = GroupMembersCache{};
        std::ifstream in(path);
        if (!in) return nullptr;
        std::string line;
        std::getline(in, line);
        while (std::getline(in, line)) {
            std::stringstream ss(line);
            int uid = 0;
            if (!(ss >> uid)) continue;
            int g = 0;
            while (ss >> g) c.byGroup[g].push_back(uid);
        }
        c.valid = true;
        c.path = path;
        c.bytes = std::move(bytes);
    }
    return &c.byGroup;
}

inline std::vector<int> followCellStickyUids(const std::unordered_map<int, TrigRow>& rows,
                                            const std::unordered_map<int, std::vector<int>>& members) {
    std::unordered_set<int> mayRefile;
    auto excludeGroup = [&](int gid) {
        if (gid <= 0) return;
        const auto it = members.find(gid);
        if (it != members.end()) mayRefile.insert(it->second.begin(), it->second.end());
    };
    for (const auto& kv : rows) {
        const TrigRow& r = kv.second;
        if (r.id != 1814 && r.id != 1049 && r.id != 1594 && r.id != 1595) {
            excludeGroup(r.target); excludeGroup(r.center); excludeGroup(r.tmodctr);
        }
        for (const auto& remap : r.remap) excludeGroup(remap.second);
    }
    std::vector<int> uids;
    for (const auto& kv : rows) {
        const TrigRow& r = kv.second;
        if (r.id != 1814 || r.target <= 0 || !r.fyCols) continue;
        const auto it = members.find(r.target);
        if (it != members.end()) for (int uid : it->second) if (!mayRefile.count(uid)) uids.push_back(uid);
    }
    std::sort(uids.begin(), uids.end());
    uids.erase(std::unique(uids.begin(), uids.end()), uids.end());
    return uids;
}

inline bool actLookOnlyId(int id) {
    static constexpr int kLook[] = {
        22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 55, 56, 57, 58, 59, 105, 744, 899, 900, 915,
        1006, 1007, 1520, 1585, 1612, 1613, 1818, 1819, 1913, 1915, 1934, 2016, 2903, 2904, 2905, 2907,
        2909, 2910, 2911, 2912, 2913, 2914, 2915, 2916, 2917, 2919, 2920, 2921, 2922, 2923, 2924, 2999,
        3009, 3010, 3014, 3015, 3020, 3021, 3029, 3030, 3031, 3602, 3603, 3605, 3606, 3608, 3612, 3613,
        3642, 3662};
    return std::binary_search(std::begin(kLook), std::end(kLook), id);
}

inline bool actLookOnlyChain(const TrigRow& M, const std::unordered_map<int, TrigRow>& trig,
                             const std::unordered_map<int, std::vector<int>>& byGroup, int depth,
                             std::unordered_set<int>& seen) {
    if (actLookOnlyId(M.id)) return true;
    if (M.id != 1268 || depth >= 6) return false;
    const auto gi = byGroup.find(M.target);
    if (gi == byGroup.end()) return true;
    for (const int u : gi->second) {
        const auto t = trig.find(u);
        if (t == trig.end() || !seen.insert(u).second) continue;
        if (!actLookOnlyChain(t->second, trig, byGroup, depth + 1, seen)) return false;
    }
    return true;
}

inline bool g_startCount = true;
inline std::unordered_map<int, TrigRow> g_startCounts;

template <class Fn>
inline void forTogglesHolding(int uid, const std::unordered_map<int, TrigRow>& trig,
                              const std::unordered_map<int, std::vector<int>>& byGroup, Fn&& fn) {
    for (const auto& kv : trig) {
        const TrigRow& X = kv.second;
        if (X.id != 1049 || X.togon < 0 || X.target == 0 || X.uid == uid) continue;
        const auto gi = byGroup.find(X.target);
        if (gi == byGroup.end()
            || std::find(gi->second.begin(), gi->second.end(), uid) == gi->second.end())
            continue;
        fn(X);
    }
    for (const auto& kv : g_startCounts) {
        const TrigRow& X = kv.second;
        if (X.uid == uid) continue;
        const auto gi = byGroup.find(X.target);
        if (gi != byGroup.end() && std::find(gi->second.begin(), gi->second.end(), uid) != gi->second.end()) fn(X);
    }
}

inline bool offByStartCount(int uid, double cx, const std::unordered_map<int, std::vector<int>>& byGroup) {
    const TrigRow* last = nullptr;
    for (const auto& kv : g_startCounts) {
        const TrigRow& X = kv.second;
        const auto gi = byGroup.find(X.target);
        if (X.uid == uid || X.cx >= cx || gi == byGroup.end() || std::find(gi->second.begin(), gi->second.end(), uid) == gi->second.end()) continue;
        if (!last || X.cx > last->cx || (X.cx == last->cx && X.uid > last->uid)) last = &X;
    }
    return last && last->togon == 0;
}
inline bool offAtCrossing(const TrigRow& T, const std::unordered_map<int, TrigRow>& trig,
                          const std::unordered_map<int, std::vector<int>>& byGroup,
                          bool* spawnOn = nullptr) {
    const TrigRow* last = nullptr;
    bool sOn = false;
    forTogglesHolding(T.uid, trig, byGroup, [&](const TrigRow& X) {
        if (X.spawn) {
            if (X.togon == 1) sOn = true;
            return;
        }
        if (X.touch || X.cx >= T.cx) return;
        if (!g_startCounts.empty() && offByStartCount(X.uid, X.cx, byGroup)) return;
        if (!last || X.cx > last->cx || (X.cx == last->cx && X.uid > last->uid)) last = &X;
    });
    if (spawnOn) *spawnOn = sOn;
    return last && last->togon == 0;
}

inline void loadStartCounts(const std::string& trigPath, const std::string& grpPath) {
    g_startCounts.clear();
    if (!g_startCount || trigPath.empty()) return;
    const auto* rows = trigRowsCached(trigPath);
    const auto* mem = grpPath.empty() ? nullptr : groupMembersCached(grpPath);
    if (!rows || !mem) return;
    auto cells = [](const std::string& l) {
        std::vector<std::string> v;
        std::stringstream ss(l);
        for (std::string c; std::getline(ss, c, ',');) { while (!c.empty() && (c.back() == '\r' || c.back() == '\n')) c.pop_back(); v.push_back(c); }
        return v;
    };
    struct Ext { int id = 0, spawn = 0, touch = 0, item1 = 0, target = 0; double cx = 0; std::vector<unsigned> raw; };
    std::unordered_map<int, Ext> ext;
    {
        const size_t cut = trigPath.find_last_of("/\\");
        std::ifstream f((cut == std::string::npos ? std::string(".") : trigPath.substr(0, cut)) + "/trigext.txt");
        std::string l;
        if (!f || !std::getline(f, l)) return;
        std::map<std::string, size_t> col;
        const auto h = cells(l);
        for (size_t i = 0; i < h.size(); ++i) col[h[i]] = i;
        for (const char* n : {"uid", "id", "cx", "spawn", "touch", "item1", "target", "itemraw"}) if (!col.count(n)) return;
        while (std::getline(f, l)) {
            const auto c = cells(l);
            if (c.size() < h.size()) continue;
            Ext e;
            e.id = std::atoi(c[col["id"]].c_str()); e.cx = std::atof(c[col["cx"]].c_str()); e.spawn = std::atoi(c[col["spawn"]].c_str()); e.touch = std::atoi(c[col["touch"]].c_str());
            e.item1 = std::atoi(c[col["item1"]].c_str()); e.target = std::atoi(c[col["target"]].c_str());
            if (c[col["itemraw"]] != "-") { std::stringstream rs(c[col["itemraw"]]); for (std::string w; std::getline(rs, w, ':');) e.raw.push_back((unsigned)std::strtoul(w.c_str(), nullptr, 16)); }
            ext[std::atoi(c[col["uid"]].c_str())] = e;
        }
    }
    std::vector<const TrigRow*> counts;
    for (const auto& kv : *rows) {
        const TrigRow& C = kv.second;
        if (C.id == 1811 && !C.spawn && !C.touch && C.cx < 0.0 && C.target != 0 && C.actgrp >= 0) counts.push_back(&C);
    }
    std::sort(counts.begin(), counts.end(), [](const TrigRow* a, const TrigRow* b) { return a->cx != b->cx ? a->cx < b->cx : a->uid < b->uid; });
    for (const TrigRow* pc : counts) {
        const TrigRow& C = *pc;
        bool spawnOn = false;
        if (offAtCrossing(C, *rows, *mem, &spawnOn) || spawnOn) continue;
        long long n = 0;
        bool known = true;
        for (const auto& e : ext) {
            const Ext& E = e.second;
            const bool behind = !E.spawn && !E.touch && E.cx < C.cx;
            if (behind && (E.id == 1268 || E.id == 1912 || E.id == 2068 || E.id == 3607 || E.id == 3620)) known = false;
            if (E.id == 3614 && E.item1 == C.item) known = false;
            if (E.id == 3619 && E.target == C.item) known = false;
            if (E.id != 1817 || E.item1 != C.item) continue;
            if (E.spawn) continue;
            if (E.touch) { if (E.cx + 15.0 >= -15.0) known = false; continue; }
            if (E.cx >= C.cx) continue;
            TrigRow P{};
            P.uid = e.first; P.cx = E.cx;
            bool pOn = false;
            const bool pOff = offAtCrossing(P, *rows, *mem, &pOn);
            if (pOn) { known = false; continue; }
            if (pOff) continue;
            if (E.raw.size() < 3 || (int)E.raw[1] != 0 || ((E.raw[2] >> 8) & 0xffu) != 0) { known = false; continue; }
            n += (int)E.raw[0];
        }
        const bool hit = C.cmode <= 0 ? n == C.count : (C.cmode == 1 ? C.count < n : (C.cmode == 2 && n < C.count));
        if (!known || !hit) continue;
        TrigRow X = C;
        X.id = 1049;
        X.togon = C.actgrp != 0 ? 1 : 0;
        g_startCounts.emplace(C.uid, X);
    }
    for (const auto& kv : g_startCounts)
        std::printf("startcount: uid %d (item %d, x %.0f) switches group %d %s at the start\n", kv.first, kv.second.item, kv.second.cx, kv.second.target, kv.second.togon ? "on" : "off");
}

inline bool boxArmsTrigger(int uid, const std::unordered_map<int, TrigRow>& trig,
                           const std::unordered_map<int, std::vector<int>>& byGroup) {
    for (const auto& kv : trig) {
        const TrigRow& B = kv.second;

        const bool touchToggleOn = B.id == 1049 && B.touch && B.togon == 1;
        if (!touchToggleOn && (B.id != 1594 || B.actgrp != 1) || B.spawn || B.target == 0) continue;
        const auto gi = byGroup.find(B.target);
        if (gi != byGroup.end() && std::find(gi->second.begin(), gi->second.end(), uid) != gi->second.end())
            return true;
    }
    return false;
}

inline bool loadCollectibles(const std::string& path) {
    g_collect.clear();
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        int uid = 0, id = 0, item = 0, points = 0, pickup = 0, toggle = 0, sub = 0;
        double cx = 0, cy = 0, w = 0, h = 0;
        if (std::sscanf(line.c_str(), "%d,%d,%lf,%lf,%lf,%lf,%d,%d,%d,%d,%d",
                        &uid, &id, &cx, &cy, &w, &h, &item, &points, &pickup,
                        &toggle, &sub) < 9)
            continue;

        if (item != 0 && id != 1816 && id != 1615) g_itemGiver[uid] = item;
        if (!pickup || item == 0) continue;
        g_collect.push_back({cx, cy, w * 0.5, h * 0.5, item, uid});
    }
    std::sort(g_collect.begin(), g_collect.end(),
              [](const Collectible& a, const Collectible& b) {
                  return a.cx < b.cx || (a.cx == b.cx && a.cy < b.cy);
              });
    return true;
}

inline bool countItemWalkFed(int item) {
    bool any = false;
    for (const Collectible& c : g_collect)
        if (c.item == item) any = true;
    if (!any) return false;
    for (const auto& kv : g_itemGiver) {
        if (kv.second != item) continue;
        bool walk = false;
        for (const Collectible& c : g_collect)
            if (c.uid == kv.first) { walk = true; break; }
        if (!walk) return false;
    }
    return true;
}

template <class F>
inline bool countItemTapFed(int item, F&& giverBehindTap) {
    bool tap = false;
    for (const auto& kv : g_itemGiver) {
        if (kv.second != item) continue;
        bool walk = false;
        for (const Collectible& c : g_collect)
            if (c.uid == kv.first) { walk = true; break; }
        if (walk) continue;
        if (!giverBehindTap(kv.first)) return false;
        tap = true;
    }
    return tap;
}

inline bool g_trigDump = false;

inline bool g_trigEffect = false;

inline bool g_stopDump = false;

inline double g_trigWinNear = -1e18;

inline size_t g_trigTotal = 0, g_trigRelevantN = 0, g_trigKept = 0,
              g_trigDroppedRelevant = 0;

inline size_t g_trigDroppedBehind = 0, g_trigDroppedAhead = 0;

inline std::unordered_set<int> g_trigDroppedOrbObjs;

inline std::unordered_set<int> g_trigDroppedAheadObjs;
inline double g_trigMaxKeptX = 0.0;

inline double g_trigFirstAheadX = 1e300;

inline std::unordered_map<int, int> loadObjTypesFrom(std::istream& in, std::unordered_set<int>* rotSpawn = nullptr);
inline std::unordered_map<int, int> loadObjTypes(const std::string& objPath, std::unordered_set<int>* rotSpawn = nullptr) {
    std::ifstream in(objPath);
    if (!in) return {};
    return loadObjTypesFrom(in, rotSpawn);
}

inline std::unordered_set<int> g_rotSpawnPre;

inline std::unordered_map<int, int> loadObjTypesFrom(std::istream& in, std::unordered_set<int>* rotSpawn) {
    std::unordered_map<int, int> out;
    std::string line;
    if (!std::getline(in, line)) return out;
    int iu = -1, it = -1, ii = -1, is = -1, ih = -1, n = 0;
    {
        std::stringstream hs(line);
        std::string c;
        while (std::getline(hs, c, ',')) {
            if (c == "uid") iu = n;
            else if (c == "type") it = n;
            else if (c == "id") ii = n;
            else if (c == "spawn") is = n;
            else if (c == "touch") ih = n;
            ++n;
        }
    }
    if (iu < 0 || it < 0) return out;
    while (std::getline(in, line)) {
        std::stringstream ss(line);
        std::string c;
        int i = 0, uid = -1, ty = -1, id = 0, spawn = 0, touch = 0;
        while (std::getline(ss, c, ',')) {
            if (i == iu) uid = std::atoi(c.c_str());
            else if (i == it) ty = std::atoi(c.c_str());
            else if (i == ii) id = std::atoi(c.c_str());
            else if (i == is) spawn = std::atoi(c.c_str());
            else if (i == ih) touch = std::atoi(c.c_str());
            ++i;
        }
        if (uid >= 0 && ty >= 0) out[uid] = ty;
        if (rotSpawn && uid >= 0 && (id == 2899 || id == 2900) && spawn == 1 && touch != 1) rotSpawn->insert(uid);
    }
    return out;
}

inline bool g_touchRotGp = true;
struct RotTouchBox { int uid = -1; double cx = 0.0, cy = 0.0, hw = 0.0, hh = 0.0; };

inline std::vector<RotTouchBox> g_rotTouchBoxes;
inline std::vector<RotTouchBox> loadRotTouchBoxes(std::istream& in) {
    std::vector<RotTouchBox> out;
    std::string line;
    if (!std::getline(in, line)) return out;
    int iid = -1, iu = -1, ix = -1, iy = -1, iw = -1, ih = -1, it = -1, isp = -1, n = 0;
    {
        std::stringstream hs(line);
        std::string c;
        while (std::getline(hs, c, ',')) {
            if (c == "id") iid = n; else if (c == "uid") iu = n; else if (c == "cx") ix = n; else if (c == "cy") iy = n;
            else if (c == "w") iw = n; else if (c == "h") ih = n; else if (c == "touch") it = n; else if (c == "spawn") isp = n;
            ++n;
        }
    }
    if (iid < 0 || iu < 0 || ix < 0 || iy < 0 || iw < 0 || ih < 0 || it < 0 || isp < 0) return out;
    while (std::getline(in, line)) {
        std::stringstream ss(line);
        std::string c;
        int i = 0, id = 0, uid = -1, touch = 0, spawn = 0;
        double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
        while (std::getline(ss, c, ',')) {
            if (i == iid) id = std::atoi(c.c_str()); else if (i == iu) uid = std::atoi(c.c_str());
            else if (i == ix) x = std::atof(c.c_str()); else if (i == iy) y = std::atof(c.c_str());
            else if (i == iw) w = std::atof(c.c_str()); else if (i == ih) h = std::atof(c.c_str());
            else if (i == it) touch = std::atoi(c.c_str()); else if (i == isp) spawn = std::atoi(c.c_str());
            ++i;
        }
        if (id == 2900 && uid >= 0 && touch == 1 && spawn == 0 && w > 0.0 && h > 0.0) out.push_back({uid, x, y, w * 0.5, h * 0.5});
    }
    return out;
}

inline std::unordered_map<int, std::pair<double, double>> loadObjPos(std::istream& in) {
    std::unordered_map<int, std::pair<double, double>> out;
    std::string line;
    if (!std::getline(in, line)) return out;
    int iu = -1, ix = -1, iy = -1, n = 0;
    {
        std::stringstream hs(line);
        std::string c;
        while (std::getline(hs, c, ',')) {
            if (c == "uid") iu = n;
            else if (c == "cx") ix = n;
            else if (c == "cy") iy = n;
            ++n;
        }
    }
    if (iu < 0 || ix < 0 || iy < 0) return out;
    while (std::getline(in, line)) {
        std::stringstream ss(line);
        std::string c;
        int i = 0, uid = -1;
        double x = 0.0, y = 0.0;
        while (std::getline(ss, c, ',')) {
            if (i == iu) uid = std::atoi(c.c_str());
            else if (i == ix) x = std::atof(c.c_str());
            else if (i == iy) y = std::atof(c.c_str());
            ++i;
        }
        if (uid >= 0) out[uid] = {x, y};
    }
    return out;
}

inline std::unordered_map<int, double> loadObjSpawnX(std::istream& in) {
    std::unordered_map<int, double> out;
    std::string line;
    if (!std::getline(in, line)) return out;
    int iu = -1, ix = -1, is = -1, n = 0;
    {
        std::stringstream hs(line);
        std::string c;
        while (std::getline(hs, c, ',')) {
            if (c == "uid") iu = n;
            else if (c == "cx") ix = n;
            else if (c == "spawn") is = n;
            ++n;
        }
    }
    if (iu < 0 || ix < 0 || is < 0) return out;
    while (std::getline(in, line)) {
        std::stringstream ss(line);
        std::string c;
        int i = 0, uid = -1, sp = 0;
        double x = 0.0;
        while (std::getline(ss, c, ',')) {
            if (i == iu) uid = std::atoi(c.c_str());
            else if (i == ix) x = std::atof(c.c_str());
            else if (i == is) sp = std::atoi(c.c_str());
            ++i;
        }
        if (uid >= 0 && sp == 1) out[uid] = x;
    }
    return out;
}

inline bool collidableType(int t) {
    return t == 0 || t == 2 || t == 21 || t == 47;
}

inline bool activatorTargetSafe(int t) {
    return t == 0 || t == 21 || t == 22 || t == 31 || t == 11 || t == 12 || t == 13
        || t == 29 || t == 32 || t == 35 || t == 37 || t == 38 || t == 43 || t == 7;
}

inline int itemCompareGate(const TrigRow& T) {
    if (T.id != 3620 || !T.cmpCols) return 0;
    if (T.i1mode != 1 || T.i2mode > 0 || T.res3 != 2 || T.mod1 != 1.0) return 0;
    if (T.item <= 0 || T.mod2 < 1.0 || T.mod2 != std::floor(T.mod2)) return 0;
    return (int)T.mod2;
}

inline bool xCrossingRow(const TrigRow& T) {
    return !T.spawn && !T.touch && T.id != 1595 && T.id != 1594 && T.id != 1611 && T.id != 1811 && T.id != 3620;
}

inline bool ringHopArmed(const TrigRow& T, const std::unordered_map<int, TrigRow>& trig,
                         const std::unordered_map<int, std::vector<int>>& byGroup, int depth = 0) {
    if (depth > 4 || T.id != 1049) return false;
    const TrigRow* last = nullptr;
    bool sOn = false;
    forTogglesHolding(T.uid, trig, byGroup, [&](const TrigRow& X) {
        if (X.spawn) {
            if (X.togon == 1) sOn = true;
            return;
        }
        if (X.touch || X.cx >= T.cx) return;
        if (!last || X.cx > last->cx || (X.cx == last->cx && X.uid > last->uid)) last = &X;
    });
    if (sOn || !last || last->togon != 1 || last->id != 1049 || !xCrossingRow(*last)) return false;
    bool xSpawnOn = false;
    if (offAtCrossing(*last, trig, byGroup, &xSpawnOn) && !xSpawnOn && boxArmsTrigger(last->uid, trig, byGroup)) return true;
    return ringHopArmed(*last, trig, byGroup, depth + 1);
}

inline std::string g_touchQuietAreas;

struct TouchQuiet {
    const std::unordered_map<int, TrigRow>& trig;
    const std::unordered_map<int, std::vector<int>>& byGroup;
    const std::unordered_map<int, int>& types;
    std::unordered_map<int, std::vector<int>> groupsOf;
    std::unordered_set<int> source;
    bool blind = false;
    static bool visual(int id) {
        for (const int v : {29, 30, 105, 744, 899, 900, 915, 1006, 1007, 1520, 1612, 1613, 3602, 3603}) if (id == v) return true;
        return false;
    }
    static bool spatial(int id) { return id == 901 || id == 1346 || id == 2067; }
    static bool activates(int id) { return id == 1049 || id == 1268 || id == 1594 || id == 1616; }
    static bool consumer(int id) { return spatial(id) || id == 1347 || id == 3006 || id == 3007 || id == 3008; }
    bool read(int uid) const {
        const auto it = groupsOf.find(uid);
        if (it != groupsOf.end()) for (const int g : it->second) if (source.count(g)) return true;
        return false;
    }
    bool matters(int uid) const {
        const auto r = trig.find(uid);
        if (r != trig.end()) return !visual(r->second.id) || read(uid);
        const auto t = types.find(uid);
        return t == types.end() || t->second != 7 || read(uid);
    }
    TouchQuiet(const std::unordered_map<int, TrigRow>& tr, const std::unordered_map<int, std::vector<int>>& bg, const std::unordered_map<int, int>& ty, const std::string& areaPath)
        : trig(tr), byGroup(bg), types(ty) {
        for (const auto& g : byGroup) for (const int u : g.second) groupsOf[u].push_back(g.first);
        std::unordered_map<int, std::vector<int>> areaCentre;
        bool readable = false;
        if (!areaPath.empty()) {
            std::ifstream in(areaPath);
            std::string line, f;
            int cu = -1, cc = -1;
            if (std::getline(in, line)) {
                std::istringstream h(line);
                for (int i = 0; std::getline(h, f, ','); ++i) { if (!f.empty() && f.back() == '\r') f.pop_back(); if (f == "uid") cu = i; if (f == "center") cc = i; }
            }
            readable = cu >= 0 && cc >= 0;
            while (readable && std::getline(in, line)) {
                std::istringstream s(line);
                int u = -1, c = 0;
                for (int i = 0; std::getline(s, f, ','); ++i) { if (i == cu) u = std::atoi(f.c_str()); if (i == cc) c = std::atoi(f.c_str()); }
                if (u >= 0 && c > 0) areaCentre[u].push_back(c);
            }
        }
        std::vector<std::pair<int, std::vector<int>>> consumers;
        for (const auto& kv : trig) {
            if (!readable && kv.second.id >= 3006 && kv.second.id <= 3008) blind = true;
            const TrigRow& r = kv.second;
            std::vector<int> rd;
            if (r.center > 0) rd.push_back(r.center);
            if (r.tmodctr > 0) rd.push_back(r.tmodctr);
            const auto a = areaCentre.find(r.uid);
            if (a != areaCentre.end()) rd.insert(rd.end(), a->second.begin(), a->second.end());
            if (consumer(r.id)) { if (!rd.empty()) consumers.push_back({r.target, rd}); }
            else if (!visual(r.id) && !activates(r.id)) {
                source.insert(rd.begin(), rd.end());
                if (r.target > 0) source.insert(r.target);
            }
        }
        for (bool changed = true; changed;) {
            changed = false;
            for (const auto& c : consumers) {
                bool fresh = false;
                for (const int g : c.second) fresh = fresh || !source.count(g);
                if (!fresh) continue;
                const auto gi = byGroup.find(c.first);
                if (gi == byGroup.end() || std::none_of(gi->second.begin(), gi->second.end(), [&](int m) { return matters(m); })) continue;
                source.insert(c.second.begin(), c.second.end());
                changed = true;
            }
        }
    }
    bool quiet(int root) const {
        if (blind) return false;
        std::vector<int> todo{root};
        std::unordered_set<int> seen;
        while (!todo.empty()) {
            const int u = todo.back();
            todo.pop_back();
            if (!seen.insert(u).second) continue;
            const auto it = trig.find(u);
            if (it == trig.end()) return false;
            const TrigRow& r = it->second;
            if (visual(r.id)) continue;
            if (!spatial(r.id) && !activates(r.id)) return false;
            if (!r.remap.empty()) return false;
            if (r.target <= 0) continue;
            const auto gi = byGroup.find(r.target);
            if (gi == byGroup.end()) continue;
            for (const int m : gi->second) {
                const auto t = trig.find(m);
                if (t != trig.end()) {
                    if (!spatial(r.id)) todo.push_back(m);
                    else if (!visual(t->second.id) || read(m)) return false;
                    continue;
                }
                const auto ty = types.find(m);
                if (ty == types.end() || ty->second != 7) return false;
                if (spatial(r.id) && read(m)) return false;
            }
        }
        return true;
    }
};

inline int tapByOf(const TrigRow& T) {
    if (!g_tapByPlayer) return 1;
    return ((!T.tdual && T.tplayer != 2) ? 1 : 0) | (T.tplayer != 1 ? 2 : 0);
}
inline std::vector<TouchTrig> loadTouchTriggers(const std::string& trigPath,
                                                const std::string& grpPath,
                                                double fromX = -1e18,
                                                const std::unordered_map<int, int>*
                                                    objTypes = nullptr,
                                                const std::unordered_map<int,
                                                    std::pair<double, double>>*
                                                    objPos = nullptr) {
    std::vector<TouchTrig> out;
    size_t nIrrelevant = 0;
    size_t nGateCosmetic = 0;
    const std::unordered_map<int, TrigRow>* trigP = trigRowsCached(trigPath);
    if (!trigP) {
        std::fprintf(stderr, "triggers: cannot open %s\n", trigPath.c_str());
        return out;
    }
    const std::unordered_map<int, TrigRow>& trig = *trigP;
    const std::unordered_map<int, std::vector<int>>* membersP = groupMembersCached(grpPath);
    if (!membersP) {
        std::fprintf(stderr, "objgroups: cannot open %s\n", grpPath.c_str());
        return out;
    }

    std::unordered_map<int, std::vector<int>> byGroup = *membersP;
    std::vector<TouchTrig> deferredTaps;
    for (const auto& kv : trig) {
        const TrigRow& T = kv.second;

        const bool isCount = (T.id == 1611 || T.id == 1811) && T.count >= 0
                             && gatesModelled();

        const bool isTapDisarm = ((T.id == 1595) && !gatesModelled() && !T.touch && !T.spawn);
        const bool isTap = ((T.id == 1595) && gatesModelled()) || isTapDisarm;

        const int cmpNeed = gatesModelled() ? itemCompareGate(T) : 0;
        const bool isCmp = cmpNeed > 0;

        bool isActivator = false, isPress = false, isSpawnRing = false;

        if (objTypes && T.id == 1594 && T.sponly == 1
            && T.target != 0 && !T.spawn) {
            const auto gi = byGroup.find(T.target);
            int bad = -1, badType = 0, nTog = 0;
            if (gi != byGroup.end())
                for (const int ou : gi->second) {
                    const auto t2 = trig.find(ou);
                    if (t2 == trig.end()) continue;
                    const TrigRow& S = t2->second;
                    if (!S.spawn || (S.id != 1049 && S.id != 1616)) { bad = ou; badType = -1; break; }
                    if (S.id != 1049) continue;
                    ++nTog;
                    const auto tg = byGroup.find(S.target);
                    if (tg == byGroup.end()) continue;
                    for (const int su : tg->second) {
                        if (trig.count(su)) continue;
                        const auto ot = objTypes->find(su);
                        const int t = ot == objTypes->end() ? -1 : ot->second;

                        if (t == 2 && S.togon == 0) continue;
                        if (!activatorTargetSafe(t) && t != 8 && t != 9 && t != 10 && t != 34) {
                            bad = su;
                            badType = t;
                            break;
                        }
                    }
                    if (bad >= 0) break;
                }
            if (gi == byGroup.end() || nTog == 0) {
                lprintf("activators: spawn ring uid %d left out - group %d spawns no "
                            "Toggle\n", T.uid, T.target);
            } else if (bad >= 0 && badType == -1) {
                lprintf("activators: spawn ring uid %d left out - group %d holds trigger "
                            "uid %d, not a spawned Toggle or Stop\n", T.uid, T.target, bad);
            } else if (bad >= 0) {
                lprintf("activators: spawn ring uid %d left out - a Toggle it spawns reaches "
                            "uid %d of type %d\n", T.uid, bad, badType);
            } else {
                isActivator = true;
                isPress = true;
                isSpawnRing = true;
                lprintf("activators: spawn ring uid %d at (%.0f,%.0f) spawns group %d "
                            "(%d Toggle(s))\n", T.uid, T.cx, T.cy, T.target, nTog);
            }
        }

        std::vector<int> armUids;
        std::vector<int> armSkip;
        std::vector<int> reArm;
        if (!isSpawnRing && objTypes && T.actgrp == 1 && T.target != 0
            && !T.spawn) {
            const auto ty = objTypes->find(T.uid);
            const bool pickup = !T.touch && ty != objTypes->end() && ty->second == 30;
            const bool press = T.id == 1594;
            if (pickup || press) {
                const auto gi = byGroup.find(T.target);
                int bad = -1, badType = 0;
                if (gi != byGroup.end())
                    for (const int ou : gi->second) {
                        if (press && trig.count(ou)) {
                            const TrigRow& M = trig.at(ou);
                            bool spawnOn = false;
                            if ((M.id == 901 || M.id == 1049) && xCrossingRow(M) && M.target != 0
                                && offAtCrossing(M, trig, byGroup, &spawnOn) && !spawnOn) {
                                armUids.push_back(ou);
                                continue;
                            }

                            if (g_touchReArm && M.touch && !M.spawn && M.target != 0 && (M.id == 901 || M.id == 1049)
                                && offAtCrossing(M, trig, byGroup, &spawnOn) && !spawnOn) {
                                reArm.push_back(ou);
                                continue;
                            }
                        }

                        if (press && trig.count(ou)) {
                            std::unordered_set<int> seenChain;
                            if (actLookOnlyChain(trig.at(ou), trig, byGroup, 0, seenChain)) continue;
                        }
                        if (trig.count(ou)) { bad = ou; badType = -1; break; }
                        const auto ot = objTypes->find(ou);
                        const int t = ot == objTypes->end() ? -1 : ot->second;

                        if (press && t == 20) {
                            armSkip.push_back(ou);
                            continue;
                        }

                        if (!activatorTargetSafe(t) && !(press && (t == 28 || t == 2))) {
                            bad = ou;
                            badType = t;
                            break;
                        }
                    }

                if (bad < 0 && armUids.empty() && !armSkip.empty()) {
                    bad = armSkip.front();
                    badType = 20;
                }
                if (gi == byGroup.end()) {
                    lprintf("activators: uid %d (id %d) left out - group %d is empty\n",
                                T.uid, T.id, T.target);
                } else if (bad >= 0 && badType == -1) {
                    lprintf("activators: uid %d (id %d) left out - group %d holds the "
                                "trigger uid %d, a chain this does not follow\n",
                                T.uid, T.id, T.target, bad);
                } else if (bad >= 0) {
                    lprintf("activators: uid %d (id %d) left out - group %d holds uid %d "
                                "of type %d, not something to stand on, collect or press\n",
                                T.uid, T.id, T.target, bad, badType);
                } else {
                    isActivator = true;
                    isPress = press;
                    if (!armUids.empty()) {
                        std::printf("boxarm: uid %d (id %d, x %.0f) switches group %d back on, %zu Move(s):",
                                    T.uid, T.id, T.cx, T.target, armUids.size());
                        for (const int u : armUids) std::printf(" %d", u);
                        std::printf("\n");
                    }
                    if (!reArm.empty()) {
                        std::printf("touchrearm: uid %d (id %d, x %.0f) switches group %d back on, %zu touch row(s):",
                                    T.uid, T.id, T.cx, T.target, reArm.size());
                        for (const int u : reArm) std::printf(" %d", u);
                        std::printf("\n");
                    }
                }
            }
        }
        if (!isActivator) {
            armUids.clear();
            armSkip.clear();
            reArm.clear();
        }

        bool isOffBox = false;

        if (!isSpawnRing && !isActivator && objTypes && T.target != 0 && !T.spawn
            && ((T.id == 1594 && T.actgrp == 0) || (T.id == 1049 && T.touch && T.togon == 0))) {
            const auto gi = byGroup.find(T.target);
            int bad = -1, badType = 0;
            if (gi != byGroup.end())
                for (const int ou : gi->second) {
                    if (trig.count(ou) && !g_rotTouchOff) { bad = ou; badType = -1; break; }
                    const auto ot = objTypes->find(ou);
                    const int t = ot == objTypes->end() ? -1 : ot->second;
                    if (!activatorTargetSafe(t) && t != 2 && !(g_rotTouchOff && (t == 20 || trig.count(ou)))) { bad = ou; badType = t; break; }
                }
            if (gi == byGroup.end()) {
                lprintf("boxoff: uid %d (id %d) left out - group %d is empty\n",
                            T.uid, T.id, T.target);
            } else if (bad >= 0) {
                lprintf("boxoff: uid %d (id %d) left out - group %d holds uid %d of type %d\n",
                            T.uid, T.id, T.target, bad, badType);
            } else {
                isActivator = true;
                isPress = T.id == 1594;
                isOffBox = true;
                lprintf("boxoff: uid %d (id %d) at (%.0f,%.0f) switches group %d off "
                            "(%zu objects)\n", T.uid, T.id, T.cx, T.cy, T.target,
                            gi->second.size());
            }
        }
        if ((!T.touch && !isCount && !isTap && !isCmp && !isActivator) || T.target == 0)
            continue;
        if (visualOnly(T.id)) continue;
        TouchTrig tt{T.cx, T.cy, T.w * 0.5, T.h * 0.5, {}};
        tt.uid = T.uid;
        tt.id = T.id;
        tt.togOn = (T.id == 1049) ? T.togon : -1;

        auto giverBehindTap = [&](int giverUid) {
            for (const auto& kv : trig) {
                if (kv.second.id != 1595 || kv.second.target == 0) continue;
                const auto gi = byGroup.find(kv.second.target);
                if (gi != byGroup.end() && std::find(gi->second.begin(), gi->second.end(), giverUid) != gi->second.end())
                    return true;
            }
            return false;
        };

        const bool countAct = isCount && T.actgrp >= 0
            && (countItemWalkFed(T.item) || countItemTapFed(T.item, giverBehindTap));
        if (countAct) tt.togOn = T.actgrp;
        if (isCount) {
            tt.item = T.item;
            tt.count = T.count;
            tt.cmode = T.cmode > 0 ? T.cmode : 0;
        }
        if (isCmp) {
            tt.item = T.item;
            tt.count = cmpNeed;
            tt.cmode = 3;
        }
        tt.tap = isTap;
        if (isTap) tt.tapBy = (uint8_t)tapByOf(T);

        if (g_touchOwnOff && T.touch) {
            bool chained = false;
            forTogglesHolding(T.uid, trig, byGroup, [&](const TrigRow& X) {
                if (X.spawn || X.touch) {
                    chained = true;
                    return;
                }
                tt.ownTog.push_back({X.uid, X.cx, (uint8_t)(X.togon == 1), -1});
            });
            if (chained) tt.ownTog.clear();
            std::sort(tt.ownTog.begin(), tt.ownTog.end(),
                      [](const TouchTrig::OwnTog& a, const TouchTrig::OwnTog& b) {
                          return a.cx < b.cx || (a.cx == b.cx && a.uid < b.uid);
                      });
        }

        if (T.id == 1049 && T.togon >= 0) {
            const auto gi = byGroup.find(T.target);
            if (gi != byGroup.end())
                for (const int ou : gi->second)
                    if (!trig.count(ou))
                        tt.togEv.push_back({ou, (uint8_t)(T.togon == 1), 0.0, T.target});
                    else if (xCrossingRow(trig.at(ou))) {
                        tt.trigTog.push_back({ou, (uint8_t)(T.togon == 1), 0.0});

                        if (g_ringChainHop && T.togon == 1) {
                            std::vector<int> hop{ou};
                            for (size_t hi = 0; hi < hop.size() && hi < 16; ++hi) {
                                const TrigRow& H = trig.at(hop[hi]);
                                if (H.id != 1049 || H.togon != 1 || H.target == 0) continue;
                                const auto hg = byGroup.find(H.target);
                                if (hg == byGroup.end()) continue;
                                for (const int o2 : hg->second) {
                                    const auto r2 = trig.find(o2);
                                    if (r2 == trig.end() || !xCrossingRow(r2->second) || !ringHopArmed(r2->second, trig, byGroup)) continue;
                                    if (std::find(hop.begin(), hop.end(), o2) != hop.end()) continue;
                                    hop.push_back(o2);
                                    tt.trigTog.push_back({o2, (uint8_t)1, 0.0});
                                }
                            }
                        }
                    }
        }

        if (countAct) {
            tt.countAct = true;
            const auto gi = byGroup.find(T.target);
            if (gi != byGroup.end())
                for (const int ou : gi->second)
                    if (!trig.count(ou)) tt.togEv.push_back({ou, (uint8_t)(T.actgrp == 1), 0.0, T.target});
        }

        tt.activator = isActivator;

        tt.press = isPress || (T.id == 1594 && T.touch && !T.spawn);
        tt.spawnRing = isSpawnRing;
        tt.offSwitch = isOffBox;
        if (g_rotTouchOff && isOffBox) {
            const auto gOff = byGroup.find(T.target);
            if (gOff != byGroup.end()) tt.offUids = gOff->second;
        }

        if (isActivator && !isSpawnRing && !(isOffBox && T.id == 1049))
            for (const int ou : byGroup[T.target]) {

                if (!armUids.empty() && (std::find(armUids.begin(), armUids.end(), ou) != armUids.end()
                                         || std::find(armSkip.begin(), armSkip.end(), ou) != armSkip.end()))
                    continue;
                if (!reArm.empty() && std::find(reArm.begin(), reArm.end(), ou) != reArm.end()) continue;
                tt.togEv.push_back({ou, (uint8_t)(isOffBox ? 0 : 1), 0.0, T.target});
            }
        for (const int u : armUids) tt.trigTog.push_back({u, 1, 0.0});
        tt.reArmUids = reArm;
        struct Item {
            int group; float dx, dy; double dur; int ease; double erate;
            double lock, lockY;

            std::vector<std::pair<int, int>> remap;

            int mover = 0;
            uint8_t tmode = 0;
            float tdx = 0.f, tdy = 0.f;

            double sdelay = 0.0;
            bool root = false;

            double fireS = 0.0;
            bool ordered = false;

            bool togHop = false;
        };

        const bool rootTurns = (T.deg != 0.0 || T.t360 != 0);
        const bool rootMoves = (T.ox != 0.0 || T.oy != 0.0 || rootTurns);

        size_t nInert = 0;
        size_t nTogHopSkip = 0;
        double maxDur = 0.0, maxLock = 0.0, maxOff = 0.0;
        std::vector<Item> stack{{T.target, (float)T.ox, (float)T.oy,
                                 rootMoves ? T.dur * kTicksPerSecond : 0.0,
                                 rootMoves ? T.ease : 0,
                                 rootMoves ? T.erate : 2.0,
                                 lockWindowTicks(T.lockx, T.dur),
                                 lockWindowTicks(T.locky, T.dur),
                                 g_spawnRemap ? T.remap
                                              : std::vector<std::pair<int, int>>{}}};
        stack[0].mover = rootMoves ? T.uid : 0;
        stack[0].root = true;
        stack[0].togHop = (T.id == 1049);
        if (T.id == 1268) {
            stack[0].fireS = chainDelayS(T);
            stack[0].ordered = T.sordd != 0;
        }

        int guard = 0;

        std::set<std::tuple<int, float, float, double>> tailSeen;
        std::set<std::tuple<int, float, float, double, int, double, double, double, std::vector<std::pair<int, int>>, int, int, float, float, double, bool, double, bool, bool>> walked;
        int tailSteps = 0;
        while (!stack.empty()) {
            if (guard++ >= 4096) {
                char wb[256];
                std::snprintf(wb, sizeof(wb), "a touch trigger's spawn chain was cut (trigger uid %d, group %d, stack %zu; the last %d steps visited %zu distinct (group, offset, duration) states)", T.uid, T.target, stack.size(), tailSteps, tailSeen.size());
                guardHit("loadTouchTriggers: the spawn-chain walk", 4096, wb);
                break;
            }
            const Item it = stack.back();
            stack.pop_back();
            if (guard > 4000) { ++tailSteps; tailSeen.insert(std::make_tuple(it.group, it.dx, it.dy, it.dur)); }
            if (g_touchVisited && !walked.insert(std::make_tuple(it.group, it.dx, it.dy, it.dur, it.ease, it.erate, it.lock, it.lockY, it.remap, it.mover, (int)it.tmode,
                                                                 it.tdx, it.tdy, 0.0, it.root, 0.0, it.ordered, it.togHop)).second)
                continue;
            const auto g = byGroup.find(it.group);
            if (g == byGroup.end()) continue;

            double xFirst = 1e18;
            if (it.ordered)
                for (const int ou : g->second) {
                    const auto sx = g_spawnableX.find(ou);
                    if (sx != g_spawnableX.end()) xFirst = std::min(xFirst, sx->second);
                    const auto tr = trig.find(ou);
                    if (tr != trig.end() && tr->second.spawn)
                        xFirst = std::min(xFirst, tr->second.cx);
                }
            for (const int uid : g->second) {
                const auto t2 = trig.find(uid);
                if (t2 != trig.end()) {

                    if (it.togHop && t2->second.spawn) {
                        ++nTogHopSkip;
                        continue;
                    }
                    if (t2->second.target == 0) continue;

                    bool reOn = false;
                    if (it.root && T.id == 1049 && T.togon == 1 && T.touch
                        && !t2->second.spawn && !t2->second.touch && t2->second.id == 901
                        && t2->second.cx > T.cx && objPos) {
                        bool spawnOn = false;
                        if (offAtCrossing(t2->second, trig, byGroup, &spawnOn) && !spawnOn) {
                            const auto mg = byGroup.find(t2->second.target);
                            reOn = mg != byGroup.end() && !mg->second.empty();
                            if (reOn)
                                for (const int ou : mg->second) {
                                    const auto pi = objPos->find(ou);
                                    if (pi != objPos->end() && pi->second.first < t2->second.cx) {
                                        reOn = false;
                                        break;
                                    }
                                }
                            lprintf("triggers: box uid %d switches the Move uid %d (x=%.0f) "
                                        "back on - %s\n", T.uid, t2->second.uid, t2->second.cx,
                                        reOn ? "the box moves its group"
                                             : "left out, its group is not all past its x");
                        }
                    }
                    if (!t2->second.spawn && !reOn) continue;
                    if (visualOnly(t2->second.id)) continue;
                    if (g_noActChain && waitingActivator(t2->second.id)) {
                        lprintf("noactchain: box uid %d: activator uid %d (id %d, group %d) not followed\n", T.uid, t2->second.uid, t2->second.id, t2->second.target);
                        continue;
                    }

                    const double fireT2 = it.fireS
                        + ((it.ordered && xFirst < 1e17)
                               ? std::max(0.0, (t2->second.cx - xFirst) / 311.5801086425781)
                               : 0.0);

                    if (gatesModelled() && itemCompareGate(t2->second) > 0) continue;

                    if (gatesModelled()
                        && ((((t2->second.id == 1611 || t2->second.id == 1811)
                              && t2->second.count >= 0))
                            || t2->second.id == 1595)) {
                        tt.spawnsRoots.push_back(t2->second.uid);
                        continue;
                    }

                    if (t2->second.id == 1616) {
                        const int sg = remapGroup(it.remap, t2->second.target);
                        const auto sgi = byGroup.find(sg);
                        if (sgi != byGroup.end())
                            for (const int su : sgi->second)
                                if (trig.count(su)) tt.stops.push_back(su);
                        continue;
                    }

                    if (objPos && t2->second.id == 901
                        && t2->second.mvtgt == 1) {
                        auto posOfGroup = [&](int grp, double& x, double& y) {
                            const auto gi = byGroup.find(grp);
                            if (gi == byGroup.end()) return false;
                            for (const int ou : gi->second) {
                                const auto pi = objPos->find(ou);
                                if (pi != objPos->end()) {
                                    x = pi->second.first; y = pi->second.second;
                                    return true;
                                }
                            }
                            return false;
                        };
                        double tx = 0, ty = 0, rx = 0, ry = 0;
                        if (posOfGroup(remapGroup(it.remap, t2->second.center), tx, ty)
                            && posOfGroup(remapGroup(it.remap, t2->second.tmodctr),
                                          rx, ry)) {
                            Item nx{remapGroup(it.remap, t2->second.target),
                                    it.dx, it.dy, t2->second.dur * kTicksPerSecond,
                                    t2->second.ease, t2->second.erate,
                                    it.lock, it.lockY, it.remap};
                            nx.mover = t2->second.uid;

                            nx.tmode = (uint8_t)(1 + std::clamp(t2->second.mvaxis, 0, 2));
                            nx.tdx = (float)(tx - rx);
                            nx.tdy = (float)(ty - ry);
                            nx.fireS = fireT2;
                            stack.push_back(std::move(nx));
                            continue;
                        }
                    }

                    if (t2->second.id == 1049 && t2->second.togon >= 0) {
                        const int tg = remapGroup(it.remap, t2->second.target);
                        const auto gi = byGroup.find(tg);
                        const double dl = it.sdelay + chainDelayS(t2->second) * kTicksPerSecond;
                        if (gi != byGroup.end())
                            for (const int ou : gi->second)
                                if (!trig.count(ou)) {
                                    tt.togEv.push_back({ou,
                                        (uint8_t)(t2->second.togon == 1), dl, tg});

                                    if (t2->second.togon == 1)
                                        tt.togOnUids.push_back(ou);
                                } else if (xCrossingRow(trig.at(ou))) {
                                    tt.trigTog.push_back({ou,
                                        (uint8_t)(t2->second.togon == 1), dl});
                                }
                    }
                    const bool turns = (t2->second.deg != 0.0
                                        || t2->second.t360 != 0);
                    const bool moves = (t2->second.ox != 0.0
                                        || t2->second.oy != 0.0 || turns);
                    const double d2 = t2->second.dur * kTicksPerSecond;
                    const bool longer = moves && d2 >= it.dur;
                    stack.push_back({remapGroup(it.remap, t2->second.target),
                                     it.dx + (float)t2->second.ox,
                                     it.dy + (float)t2->second.oy,
                                     longer ? d2 : it.dur,
                                     longer ? t2->second.ease : it.ease,
                                     longer ? t2->second.erate : it.erate,
                                     std::max(it.lock, lockWindowTicks(t2->second.lockx, t2->second.dur)),
                                     std::max(it.lockY, lockWindowTicks(t2->second.locky, t2->second.dur)),
                                     g_spawnRemap
                                         ? composeRemap(t2->second.remap, it.remap)
                                         : std::vector<std::pair<int, int>>{}});

                    stack.back().mover = moves ? t2->second.uid : it.mover;
                    stack.back().tmode = it.tmode;
                    stack.back().tdx = it.tdx;
                    stack.back().tdy = it.tdy;

                    stack.back().sdelay = it.sdelay + chainDelayS(t2->second) * kTicksPerSecond;
                    stack.back().togHop = (t2->second.id == 1049);

                    {
                        const bool sp = t2->second.id == 1268;
                        stack.back().fireS = fireT2 + (sp ? chainDelayS(t2->second) : 0.0);
                        stack.back().ordered = sp && t2->second.sordd != 0;
                    }
                } else {

                    const double off = std::max(std::fabs((double)it.dx),
                                                std::fabs((double)it.dy));
                    if (off == 0.0 && it.dur == 0.0 && it.lock == 0.0
                        && it.lockY == 0.0)
                        ++nInert;
                    maxOff = std::max(maxOff, off);
                    maxDur = std::max(maxDur, it.dur);
                    maxLock = std::max(maxLock, std::max(it.lock, it.lockY));
                    tt.ctl.push_back({uid, it.dx, it.dy, it.dur, it.ease,
                                      it.erate, it.lock, it.lockY});
                    tt.ctl.back().mover = it.mover;
                    tt.ctl.back().tmode = it.tmode;
                    tt.ctl.back().tdx = it.tdx;
                    tt.ctl.back().tdy = it.tdy;
                    tt.ctl.back().spawnLag = spawnLagTicks(it.fireS);
                }
            }
        }

        if (isTap && !(T.thold == 0 && T.ttog == 1)) tt.trigTog.clear();

        const bool trigOff = std::any_of(tt.trigTog.begin(), tt.trigTog.end(),
                                         [](const TouchTrig::TogEv& e) { return e.on == 0; });

        if (isTapDisarm) {
            if (!trigOff) continue;
            tt.ctl.clear();
            tt.togOnUids.clear();
            tt.spawnsRoots.clear();
            tt.stops.clear();
        }

        if ((isCount || isTap || isCmp) && !T.touch && !g_coinUids.empty() && !g_worldGates) {
            for (const TrigCtl& c : tt.ctl)
                if (g_coinUids.count(c.uid)) { tt.reachesCoin = true; break; }

            bool feedsItem = false;
            if (isTap && !tt.reachesCoin)
                for (const TrigCtl& c : tt.ctl)
                    if (g_itemGiver.count(c.uid)) { feedsItem = true; break; }
            if (!tt.reachesCoin && !feedsItem) continue;

            if (feedsItem)
                for (const auto& sv : trig) {
                    const TrigRow& S = sv.second;

                    if (S.id != 1616 || S.spawn || S.cx <= T.cx)
                        continue;
                    const auto sg = byGroup.find(S.target);
                    if (sg == byGroup.end()) continue;
                    bool halts = false;
                    for (const int u : sg->second) {
                        if (u == T.uid) { halts = true; break; }
                        for (const TrigCtl& c : tt.ctl)
                            if (c.uid == u && g_itemGiver.count(u)) { halts = true; break; }
                        if (halts) break;
                    }
                    if (halts && S.cx < tt.tapCloseX) {
                        tt.tapCloseX = S.cx;
                        tt.tapCloseY = S.cy;
                        tt.tapCloseChan = S.chan;
                        tt.tapCloseTouch = S.touch != 0;
                        tt.tapCloseHw = S.w * 0.5;
                        tt.tapCloseHh = S.h * 0.5;
                        tt.tapCloseUid = S.uid;
                    }
                }
            if (isTap) tt.tapChan = T.chan;
        }

        if ((nTogHopSkip || !tt.trigTog.empty())) {
            std::printf("tapdisarm: box uid %d (id %d, x %.0f) switches %zu trigger(s)", tt.uid, tt.id,
                        tt.cx, tt.trigTog.size());
            for (const TouchTrig::TogEv& e : tt.trigTog)
                std::printf(" %d:%s+%.0f", e.uid, e.on ? "on" : "off", e.delay);
            std::printf("; %zu spawn-fired trigger(s) in a Toggle's group no longer followed\n", nTogHopSkip);
        }
        int hard = objTypes ? 0 : -1;
        if (objTypes)
            for (const TrigCtl& c : tt.ctl) {
                const auto t3 = objTypes->find(c.uid);
                if (t3 != objTypes->end() && (collidableType(t3->second)
                                              || (g_portalRotSup && (t3->second == 3 || t3->second == 4 || t3->second == 5 || t3->second == 6 || t3->second == 16 || t3->second == 17 || t3->second == 18 || t3->second == 19 || t3->second == 26 || t3->second == 27 || t3->second == 33 || t3->second == 41 || t3->second == 42))))
                    ++hard;
            }
        if (g_trigDump && !tt.ctl.empty()) {
            std::printf("trigdump: uid=%d id=%d cx=%.0f cy=%.0f ctl=%zu "
                        "inert=%zu hard=%d maxoff=%.2f maxdur=%.1f "
                        "maxlock=%.1f uids=",
                        tt.uid, tt.id, tt.cx, tt.cy, tt.ctl.size(), nInert,
                        hard, maxOff, maxDur, maxLock);
            for (size_t i = 0; i < tt.ctl.size(); ++i)
                std::printf("%s%d", i ? "," : "", tt.ctl[i].uid);
            std::printf("\n");
        }

        bool spawnsRot = false;
        if (T.id == 1594 && (T.actgrp == 1 || T.sponly == 1) && T.target != 0)
            if (const auto gr = byGroup.find(T.target); gr != byGroup.end())
                for (const int u : gr->second) spawnsRot = spawnsRot || g_rotSpawnPre.count(u) > 0;
        if (objTypes && !tt.ctl.empty() && !isCount && !isTap && !isCmp && !isActivator && !spawnsRot) {
            const bool moves = nInert < tt.ctl.size();
            if (!moves && hard <= 0 && tt.togOn < 0 && !trigOff) {
                ++nIrrelevant;
                continue;
            }
        }

        if (g_worldGates && !g_coinRoute && (isCount || isTap || isCmp) && objTypes
            && !tt.ctl.empty() && hard <= 0 && tt.togOn < 0 && !trigOff) {

            if (isTap) deferredTaps.push_back(std::move(tt));
            else ++nGateCosmetic;
            continue;
        }

        const bool togArmBox = T.id == 1049 && T.touch && T.togon == 1 && !tt.trigTog.empty();
        if (!tt.ctl.empty() || trigOff || !armUids.empty() || !reArm.empty() || togArmBox) out.push_back(std::move(tt));
    }

    if (!deferredTaps.empty()) {
        std::vector<int> readItems;
        for (const TouchTrig& t : out)
            if (t.count >= 0 && t.item != 0) readItems.push_back(t.item);
        for (TouchTrig& t : deferredTaps) {
            bool feeds = false;
            for (const TrigCtl& c : t.ctl) {
                const auto gi = g_itemGiver.find(c.uid);
                if (gi == g_itemGiver.end()) continue;
                for (const int w : readItems) if (w == gi->second) { feeds = true; break; }
                if (feeds) break;
            }
            if (feeds) out.push_back(std::move(t));
            else ++nGateCosmetic;
        }
    }
    if (nGateCosmetic)
        lprintf("triggers: --worldgates left out %zu gate(s) whose chain reaches nothing "
                    "collidable and toggles nothing\n", nGateCosmetic);
    if (objTypes)
        lprintf("triggers: --trigrelevant dropped %zu box(es) that move "
                    "nothing, reach nothing collidable and toggle nothing; "
                    "%zu left to choose from\n", nIrrelevant, out.size());
    g_trigTotal = out.size() + nIrrelevant;
    g_trigRelevantN = out.size();

    g_trigDroppedBehind = 0;
    g_trigDroppedOrbObjs.clear();
    g_trigDroppedAheadObjs.clear();
    g_trigDroppedAhead = 0;
    g_trigFirstAheadX = 1e300;
    std::sort(out.begin(), out.end(),
              [](const TouchTrig& a, const TouchTrig& b) { return a.cx < b.cx; });

    std::vector<int> wantedItems;
    for (const TouchTrig& t : out)
        if (t.count >= 0 && t.item != 0) {
            bool reachesCoin = false;
            for (const TrigCtl& c : t.ctl)
                if (g_coinUids.count(c.uid)) { reachesCoin = true; break; }
            if (reachesCoin) wantedItems.push_back(t.item);
        }
    auto feedsACoin = [&](const TouchTrig& t) {
        if (wantedItems.empty() || g_itemGiver.empty()) return false;
        for (const TrigCtl& c : t.ctl) {
            auto it = g_itemGiver.find(c.uid);
            if (it == g_itemGiver.end()) continue;
            for (int w : wantedItems) if (w == it->second) return true;
        }
        return false;
    };

    if (!g_worldGates)
        out.erase(std::remove_if(out.begin(), out.end(),
                                 [&](const TouchTrig& t) {

                                     const bool off = std::any_of(
                                         t.trigTog.begin(), t.trigTog.end(),
                                         [](const TouchTrig::TogEv& e) { return e.on == 0; });
                                     return t.tap && !t.reachesCoin && !feedsACoin(t) && !off;
                                 }),
                  out.end());

    std::unordered_set<int> quiet;
    if (g_touchQuiet && (int)out.size() > kTouchBits && objTypes) {
        const TouchQuiet q(trig, *membersP, *objTypes, g_touchQuietAreas);
        for (const TouchTrig& t : out)
            if (t.count < 0 && !t.tap && !t.reachesCoin && !feedsACoin(t) && q.quiet(t.uid)) quiet.insert(t.uid);
        lprintf("triggers: --touchquiet: %zu of %zu box(es) reach nothing\n", quiet.size(), out.size());
    }
    std::vector<TouchTrig> counts;
    if ((int)out.size() > kTouchBits) {
        std::vector<TouchTrig> boxes;
        for (TouchTrig& t : out) {

            if (t.count >= 0 || t.tap || feedsACoin(t))
                counts.push_back(std::move(t));
            else boxes.push_back(std::move(t));
        }
        out.swap(boxes);
    }
    if ((int)(out.size() + counts.size()) > kTouchBits) {
        const size_t keep = (size_t)kTouchBits
                          - std::min<size_t>(counts.size(), (size_t)kTouchBits - 1);
        size_t first = 0;
        if (g_trigWinNear > -1e17) {

            double best = 1e300;
            for (size_t f = 0; f + (size_t)kTouchBits <= out.size(); ++f) {
                const double reach = std::max(
                    std::fabs(out[f].cx - g_trigWinNear),
                    std::fabs(out[f + (size_t)kTouchBits - 1].cx - g_trigWinNear));
                if (reach < best) { best = reach; first = f; }
            }
            lprintf("triggers: the rotated-frame window keeps the %d boxes nearest world "
                        "x=%.0f (within %.0f px)\n", kTouchBits, g_trigWinNear, best);
        } else if (fromX > -1e17) {

            const double lo = fromX - 200.0;
            while (first < out.size() && out[first].cx < lo) ++first;

            if (first > 0 && first < out.size()) {
                const size_t was = first;
                while (first > 0) {
                    std::unordered_set<int> moved;
                    for (const TrigCtl& c : out[first].ctl) moved.insert(c.uid);
                    bool shares = false;
                    for (const TrigCtl& c : out[first - 1].ctl)
                        if (moved.count(c.uid)) { shares = true; break; }
                    if (!shares) break;
                    --first;
                }
                if (first != was)
                    lprintf("triggers: --touchwinahead (removed) starts the window %zu box(es) back, at "
                                "x=%.0f, so it does not cut a run that moves the same objects\n",
                                was - first, out[first].cx);
            }

            if (out.size() - first < keep) first = out.size() - keep;
        }
        const size_t total = out.size();
        if (first + keep < total) g_trigFirstAheadX = out[first + keep].cx;

        std::vector<TouchTrig> window;
        window.reserve(keep);
        size_t gave = 0, took = 0;
        for (size_t i = first; i < first + keep; ++i) {
            if (quiet.count(out[i].uid)) ++gave;
            else window.push_back(out[i]);
        }
        if (g_trigWinNear <= -1e17)
            for (size_t i = first + keep; i < total && window.size() < keep; ++i)
                if (!quiet.count(out[i].uid)) { window.push_back(out[i]); ++took; }
        {
            std::unordered_set<int> inWin;
            for (const TouchTrig& w : window) inWin.insert(w.uid);
            for (size_t i = first + keep; i < total; ++i)
                if (out[i].id == 1594 && !out[i].spawnRing && !inWin.count(out[i].uid))
                    for (const auto& e : out[i].togEv) g_trigDroppedOrbObjs.insert(e.uid);
            for (size_t i = first + keep; i < total; ++i)
                if (!inWin.count(out[i].uid)) {
                    for (const TrigCtl& c : out[i].ctl) g_trigDroppedAheadObjs.insert(c.uid);
                    for (const auto& e : out[i].togEv) g_trigDroppedAheadObjs.insert(e.uid);
                }
        }
        out.swap(window);

        g_trigDroppedBehind = first;
        g_trigDroppedAhead = total - first - keep;
        lprintf("triggers: %zu touch triggers, keeping %zu from x=%.0f "
                    "(dropped %zu behind, %zu ahead)\n",
                    total, keep, out.empty() ? 0.0 : out.front().cx,
                    g_trigDroppedBehind, g_trigDroppedAhead);
        if (gave) lprintf("triggers: --touchquiet: the window leaves %zu quiet box(es) and takes %zu past its end, to x=%.0f\n", gave, took, out.empty() ? 0.0 : out.back().cx);
    }

    for (TouchTrig& t : counts) out.push_back(std::move(t));

    g_trigKept = out.size();
    g_trigDroppedRelevant = g_trigRelevantN - g_trigKept;
    g_trigMaxKeptX = out.empty() ? 0.0 : out.back().cx;

    lprintf("triggers: coverage total=%zu relevant=%zu kept=%zu "
                "droppedRelevant=%zu droppedBehind=%zu droppedAhead=%zu "
                "maxKeptX=%.0f%s\n",
                g_trigTotal, g_trigRelevantN, g_trigKept,
                g_trigDroppedRelevant, g_trigDroppedBehind, g_trigDroppedAhead,
                g_trigMaxKeptX,
                g_trigDroppedAhead ? "  UNCOVERED"
                                   : (g_trigDroppedBehind ? "  behind-only" : ""));

    for (size_t b = 0; b < out.size(); ++b) {
        if (out[b].count >= 0 && out[b].cmode == 3)
            lprintf("triggers: bit %zu uid %d ITEM COMPARE item %d at least %d,"
                        " moves %zu objects\n",
                        b, out[b].uid, out[b].item, out[b].count, out[b].ctl.size());
        else if (out[b].count >= 0)
            lprintf("triggers: bit %zu uid %d COUNT item %d %s %d, moves %zu objects\n",
                        b, out[b].uid, out[b].item,
                        out[b].cmode == 1 ? ">=" : out[b].cmode == 2 ? "<=" : "==",
                        out[b].count, out[b].ctl.size());
        else if (out[b].tap && out[b].tapCloseX < 1e17)
            lprintf("triggers: box %zu uid %d TAP at x=%.0f chan %d, counts presses"
                        " until the Stop at x=%.0f chan %d, moves %zu objects\n",
                        b, out[b].uid, out[b].cx, out[b].tapChan, out[b].tapCloseX,
                        out[b].tapCloseChan, out[b].ctl.size());
        else
            lprintf("triggers: box %zu uid %d (%.0f,%.0f) %.0fx%.0f moves %zu objects\n",
                        b, out[b].uid, out[b].cx, out[b].cy, out[b].hw * 2,
                        out[b].hh * 2, out[b].ctl.size());
    }

    for (size_t b = 0; b < out.size() && b < (size_t)kTouchBits; ++b)
            for (const int u : out[b].spawnsRoots)
                for (size_t r = 0; r < out.size() && r < (size_t)kTouchBits; ++r)
                    if (out[r].uid == u) {
                        out[r].armBy |= touchBit((int)b);
                        lprintf("triggers: bit %zu uid %d is armed by box %zu uid %d "
                                    "(spawned by its chain)\n", r, u, b, out[b].uid);
                    }

    for (size_t b = 0; b < (size_t)kTouchBits && b < out.size(); ++b)
        g_touchBoxU[b] = (float)out[b].cx;
    return out;
}

struct SpawnFire {
    int uid;
    int rootUid;
    double rootX;
    double delayS;
    double rootY = 0.0, rootHw = 0.0, rootHh = 0.0;
};

inline std::vector<SpawnFire> spawnFiresFromRoots(const std::vector<const TrigRow*>& roots,
                                                  const std::unordered_map<int, double>& want,
                                                  const std::unordered_map<int, TrigRow>& trig,
                                                  const std::unordered_map<int, std::vector<int>>& byGroup);
inline std::vector<SpawnFire> spawnFiresOf(const std::unordered_map<int, double>& want,
                                           const std::unordered_map<int, TrigRow>& trig,
                                           const std::unordered_map<int, std::vector<int>>& byGroup,
                                           bool touchRoots = false) {
    auto spawner = [](const TrigRow& r) { return r.target != 0 && (r.id == 1268 || (r.id == 1049 && r.togon == 1)); };
    std::vector<const TrigRow*> roots;
    for (const auto& kv : trig)
        if (spawner(kv.second) && !kv.second.spawn
            && (touchRoots ? kv.second.touch != 0 : (!kv.second.touch && kv.second.chan == 0)))
            roots.push_back(&kv.second);
    std::sort(roots.begin(), roots.end(), [](const TrigRow* a, const TrigRow* b) { return a->uid < b->uid; });
    return spawnFiresFromRoots(roots, want, trig, byGroup);
}
inline std::vector<SpawnFire> spawnFiresFromRoots(const std::vector<const TrigRow*>& roots,
                                                  const std::unordered_map<int, double>& want,
                                                  const std::unordered_map<int, TrigRow>& trig,
                                                  const std::unordered_map<int, std::vector<int>>& byGroup) {
    std::vector<SpawnFire> out;
    auto spawner = [](const TrigRow& r) { return r.target != 0 && (r.id == 1268 || (r.id == 1049 && r.togon == 1)); };
    struct Item {
        int group;
        double delayS;
        bool ordered;
    };
    for (const TrigRow* R : roots) {
        std::vector<Item> stack{{R->target, R->id == 1268 ? R->sdelay : 0.0, R->id == 1268 && R->sordd != 0}};
        int guard = 0;

        std::set<std::pair<int, bool>> tailGroups;
        std::set<std::tuple<int, bool, double>> tailStates;
        int tailSteps = 0;
        while (!stack.empty()) {
            if (guard++ >= 4096) {
                char wb[300];
                std::snprintf(wb, sizeof(wb), "a root's spawn fires were cut (root uid %d, target group %d, stack %zu, fires so far %zu; the last %d steps visited %zu distinct (group, ordered) and %zu distinct (group, ordered, delay) states)", R->uid, R->target, stack.size(), out.size(), tailSteps, tailGroups.size(), tailStates.size());
                guardHit("spawnFiresFromRoots: the spawn-chain walk", 4096, wb);
                break;
            }
            const Item it = stack.back();
            stack.pop_back();
            if (guard > 4000) { ++tailSteps; tailGroups.insert({it.group, it.ordered}); tailStates.insert(std::make_tuple(it.group, it.ordered, it.delayS)); }
            const auto g = byGroup.find(it.group);
            if (g == byGroup.end()) continue;
            double xFirst = 1e18;
            if (it.ordered)
                for (const int ou : g->second) {
                    const auto w = want.find(ou);
                    if (w != want.end()) xFirst = std::min(xFirst, w->second);
                    const auto tr = trig.find(ou);
                    if (tr != trig.end() && tr->second.spawn) xFirst = std::min(xFirst, tr->second.cx);
                }
            for (const int ou : g->second) {
                const auto w = want.find(ou);
                const auto tr = trig.find(ou);
                const double ownX = w != want.end() ? w->second : tr != trig.end() ? tr->second.cx : 0.0;
                const double d = it.delayS + ((it.ordered && xFirst < 1e17)
                                                  ? std::max(0.0, (ownX - xFirst) / 311.5801086425781) : 0.0);
                if (w != want.end()) {
                    bool dup = false;
                    for (const SpawnFire& f : out)
                        dup = dup || (f.uid == ou && f.rootUid == R->uid && std::fabs(f.delayS - d) < 1e-9);
                    if (!dup) out.push_back({ou, R->uid, R->cx, d, R->cy, R->w * 0.5, R->h * 0.5});
                    continue;
                }
                if (tr == trig.end()) continue;
                const TrigRow& S = tr->second;
                if (!S.spawn || S.touch || !spawner(S)) continue;
                stack.push_back({S.target, d + (S.id == 1268 ? S.sdelay : 0.0), S.id == 1268 && S.sordd != 0});
            }
        }
    }
    return out;
}

inline std::vector<std::pair<int, double>> g_chanSwitch;
inline void readChanSwitchers(const std::string& path) {
    g_chanSwitch.clear();
    std::ifstream in(path);
    if (!in) return;
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        int uid = 0, id = 0, chan = 0;
        double px = 0.0, py = 0.0;
        if (std::sscanf(line.c_str(), "%d,%d,%lf,%lf,%d", &uid, &id, &px, &py, &chan) == 5 && id == 2900)
            g_chanSwitch.push_back({chan, px});
    }
}

inline bool chanNotYetActive(const TrigRow& T) {
    if (T.chan == 0) return false;
    for (const std::pair<int, double>& s : g_chanSwitch)
        if (s.first < T.chan && s.second > T.cx) return true;
    return false;
}

inline std::unordered_map<int, double> trigQueueCx(const std::unordered_map<int, TrigRow>& trig) {
    std::vector<const TrigRow*> q;
    for (const auto& kv : trig)
        if (!kv.second.touch && !kv.second.spawn && kv.second.chan == 0) q.push_back(&kv.second);
    std::sort(q.begin(), q.end(), [](const TrigRow* a, const TrigRow* b) {
        const long long ax = (long long)a->cx, bx = (long long)b->cx;
        return ax != bx ? ax < bx : a->uid < b->uid;
    });
    std::unordered_map<int, double> out;
    double run = -1e300;
    for (const TrigRow* r : q) {
        run = std::max(run, r->cx);
        out[r->uid] = run;
    }
    return out;
}

inline std::unordered_set<int> loadSpawnReachedMovers(const std::string& trigPath, const std::string& grpPath) {
    std::unordered_set<int> out;
    gdev::g_supplyEventUids.clear();
    const std::unordered_map<int, TrigRow>* trigP = trigRowsCached(trigPath);
    const std::unordered_map<int, std::vector<int>>* membersP = groupMembersCached(grpPath);
    if (!trigP || !membersP) return out;
    const std::unordered_map<int, TrigRow>& trig = *trigP;
    const std::unordered_map<int, std::vector<int>>& byGroup = *membersP;
    for (const auto& kv : trig) {
        const TrigRow& S = kv.second;

        const bool eventRoot = S.id == 3604 && !S.touch && S.evx1 == 0 && S.evx2 == 0 && !S.events.empty();
        if ((S.id != 1268 && !eventRoot) || S.target == 0) continue;
        struct Item { int group; std::vector<std::pair<int, int>> remap; };
        std::vector<Item> stack{{S.target, g_spawnRemap ? S.remap : std::vector<std::pair<int, int>>{}}};
        std::unordered_set<int> seen;
        int guard = 0;
        while (!stack.empty()) {
            if (guard++ >= 4096) { guardHit("loadSpawnReachedMovers: the spawn-chain walk", 4096, "the set of movers a Spawn reaches was cut"); break; }
            const Item it = stack.back();
            stack.pop_back();
            if (!seen.insert(it.group).second) continue;
            const auto g = byGroup.find(it.group);
            if (g == byGroup.end()) continue;
            for (const int uid : g->second) {
                const auto t2 = trig.find(uid);
                if (t2 == trig.end() || !t2->second.spawn || t2->second.target == 0) continue;
                const int tg = remapGroup(it.remap, t2->second.target);
                if (t2->second.id == 901 || t2->second.id == 1049) {
                    const auto m = byGroup.find(tg);
                    if (m != byGroup.end()) for (const int ou : m->second) if (!trig.count(ou)) { out.insert(ou); if (eventRoot) gdev::g_supplyEventUids.insert(ou); }
                } else if (t2->second.id == 1268) {
                    stack.push_back({tg, g_spawnRemap ? composeRemap(t2->second.remap, it.remap) : std::vector<std::pair<int, int>>{}});
                }
            }
        }
    }
    return out;
}

inline std::unordered_set<int> loadCollisionChainMovers(const std::string& trigPath, const std::string& grpPath) {
    std::unordered_set<int> out;
    const std::unordered_map<int, TrigRow>* trigP = trigRowsCached(trigPath);
    const std::unordered_map<int, std::vector<int>>* membersP = groupMembersCached(grpPath);
    if (!trigP || !membersP) return out;
    const std::unordered_map<int, TrigRow>& trig = *trigP;
    const std::unordered_map<int, std::vector<int>>& byGroup = *membersP;
    for (const auto& kv : trig) {
        const TrigRow& C = kv.second;
        if (C.id != 1815 || C.target == 0) continue;
        std::vector<int> stack{C.target};
        std::unordered_set<int> seen;
        int guard = 0;
        while (!stack.empty()) {
            if (guard++ >= 4096) { guardHit("loadCollisionChainMovers: the chain walk", 4096, "the set of movers a Collision trigger reaches was cut"); break; }
            const int grp = stack.back();
            stack.pop_back();
            if (!seen.insert(grp).second) continue;
            const auto g = byGroup.find(grp);
            if (g == byGroup.end()) continue;
            for (const int uid : g->second) {
                const auto t2 = trig.find(uid);
                if (t2 == trig.end() || !t2->second.spawn || t2->second.target == 0) continue;
                const int tg = t2->second.target;
                if (t2->second.id == 1268) { stack.push_back(tg); continue; }
                const auto m = byGroup.find(tg);
                if (m != byGroup.end()) for (const int ou : m->second) if (!trig.count(ou)) out.insert(ou);
            }
        }
    }
    return out;
}

inline std::unordered_set<int> loadMovedRings(const std::string& trigPath, const std::string& grpPath) {
    std::unordered_set<int> out;
    const std::unordered_map<int, TrigRow>* trigP = trigRowsCached(trigPath);
    const std::unordered_map<int, std::vector<int>>* membersP = groupMembersCached(grpPath);
    if (!trigP || !membersP) return out;
    for (const auto& kv : *trigP) {
        const TrigRow& M = kv.second;
        if ((M.id != 901 && M.id != 1346) || M.touch || M.target == 0) continue;
        const auto g = membersP->find(M.target);
        if (g == membersP->end()) continue;
        for (const int u : g->second) {
            const auto r = trigP->find(u);
            if (r != trigP->end() && r->second.id == 1594) out.insert(u);
        }
    }
    return out;
}

inline std::unordered_set<int> loadToggleControlled(const std::string& trigPath, const std::string& grpPath) {
    std::unordered_set<int> out;
    const std::unordered_map<int, TrigRow>* trigP = trigRowsCached(trigPath);
    const std::unordered_map<int, std::vector<int>>* membersP = groupMembersCached(grpPath);
    if (!trigP || !membersP) return out;
    const std::unordered_map<int, TrigRow>& trig = *trigP;
    std::unordered_set<int> groups;
    for (const auto& kv : trig) if ((kv.second.id == 1049 || kv.second.id == 1594) && kv.second.target != 0) groups.insert(kv.second.target);
    for (bool more = true; more;) {
        more = false;
        for (const auto& kv : trig) for (const auto& pr : kv.second.remap) if (groups.count(pr.first) && groups.insert(pr.second).second) more = true;
    }
    for (const int g : groups) {
        const auto m = membersP->find(g);
        if (m != membersP->end()) for (const int u : m->second) if (!trig.count(u)) out.insert(u);
    }

    std::unordered_set<int> byBlock;
    std::vector<int> todo;
    const std::unordered_set<int> placedRings = g_orbChainOnRec ? loadMovedRings(trigPath, grpPath) : std::unordered_set<int>();
    for (const auto& kv : trig) if (kv.second.id == 1594 && kv.second.target != 0 && !placedRings.count(kv.second.uid) && byBlock.insert(kv.second.target).second) todo.push_back(kv.second.target);
    while (!todo.empty()) {
        const auto m = membersP->find(todo.back());
        todo.pop_back();
        if (m == membersP->end()) continue;
        for (const int u : m->second) {
            const auto t = trig.find(u);
            if (t != trig.end() && t->second.spawn && t->second.target != 0 && byBlock.insert(t->second.target).second) todo.push_back(t->second.target);
        }
    }
    for (const int g : byBlock) {
        const auto m = membersP->find(g);
        if (m != membersP->end()) for (const int u : m->second) out.erase(u);
    }

    std::unordered_set<int> byTap;
    for (const auto& kv : trig) if (kv.second.id == 1595 && kv.second.target != 0 && byTap.insert(kv.second.target).second) todo.push_back(kv.second.target);
    std::unordered_set<int> tapItems;
    while (!todo.empty()) {
        const auto m = membersP->find(todo.back());
        todo.pop_back();
        if (m == membersP->end()) continue;
        for (const int u : m->second) {
            const auto t = trig.find(u);
            if (t == trig.end()) continue;
            if (t->second.target != 0 && byTap.insert(t->second.target).second) todo.push_back(t->second.target);
            if (t->second.id == 1817 && t->second.item != 0 && tapItems.insert(t->second.item).second)
                for (const auto& kv : trig)
                    if ((kv.second.id == 1611 || kv.second.id == 1811) && kv.second.item == t->second.item && kv.second.target != 0 && byTap.insert(kv.second.target).second) todo.push_back(kv.second.target);
        }
    }
    for (const int g : byTap) {
        const auto m = membersP->find(g);
        if (m != membersP->end()) for (const int u : m->second) out.erase(u);
    }
    return out;
}

inline std::unordered_set<int> loadAreaTargetMovers(const std::string& trigPath, const std::string& grpPath) {
    std::unordered_set<int> out;
    const std::unordered_map<int, TrigRow>* trigP = trigRowsCached(trigPath);
    const std::unordered_map<int, std::vector<int>>* membersP = groupMembersCached(grpPath);
    if (!trigP || !membersP) return out;
    const std::unordered_map<int, TrigRow>& trig = *trigP;
    for (const auto& kv : trig) {
        const TrigRow& A = kv.second;
        if ((A.id != 3006 && A.id != 3008) || A.touch || A.target == 0) continue;
        const auto m = membersP->find(A.target);
        if (m != membersP->end()) for (const int ou : m->second) if (!trig.count(ou)) out.insert(ou);
    }
    return out;
}

inline std::vector<AutoTrig> loadAutoTriggers(const std::string& trigPath,
                                              const std::string& grpPath) {
    std::vector<AutoTrig> out;
    const std::unordered_map<int, TrigRow>* trigP = trigRowsCached(trigPath);
    if (!trigP) return out;
    const std::unordered_map<int, TrigRow>& trig = *trigP;
    const std::unordered_map<int, std::vector<int>>* membersP = groupMembersCached(grpPath);
    if (!membersP) return out;
    const std::unordered_map<int, std::vector<int>>& byGroup = *membersP;

    const std::unordered_map<int, double> queueCx = trigQueueCx(trig);
    size_t nQueued = 0;
    auto firesAt = [&](const TrigRow& T) {
        if (T.chan != 0) return T.cx;
        const auto it = queueCx.find(T.uid);
        if (it == queueCx.end() || it->second == T.cx) return T.cx;
        ++nQueued;
        return it->second;
    };
    for (const auto& kv : trig) {
        const TrigRow& T = kv.second;
        if (T.touch || T.spawn || T.target == 0) continue;
        if (T.id != 901 && T.id != 1049) continue;

        bool offInit = false;
        if (T.id == 901) {
            bool spawnOn = false;
            if (offAtCrossing(T, trig, byGroup, &spawnOn) && !spawnOn) {

                if (boxArmsTrigger(T.uid, trig, byGroup)) {
                    offInit = true;
                    std::printf("autotrig: uid %d (move, x=%.0f) is switched off when the player reaches it "
                                "- kept, a toggle block switches it back on (--boxarm)\n", T.uid, T.cx);
                } else {
                    std::printf("autotrig: uid %d (move, x=%.0f) is switched off when the player "
                                "reaches it - it moves nothing on its own\n", T.uid, T.cx);
                    continue;
                }
            }
        }

        else if (T.id == 1049) {
            bool spawnOn = false;
            if (offAtCrossing(T, trig, byGroup, &spawnOn) && !spawnOn && boxArmsTrigger(T.uid, trig, byGroup)) {
                offInit = true;
                std::printf("autotrig: uid %d (toggle, x=%.0f) is switched off when the player reaches it "
                            "- kept, a toggle block switches it back on (the toggle-ring chain)\n", T.uid, T.cx);
            } else if (g_ringChainHop && ringHopArmed(T, trig, byGroup)) {
                offInit = true;
                std::printf("autotrig: uid %d (toggle, x=%.0f) is switched on only by a Toggle that a box arms "
                            "- kept, disarmed until the box has fired (--ringchainhop)\n", T.uid, T.cx);
            }
        }
        AutoTrig at;
        at.offInit = offInit ? 1 : 0;
        at.uid = T.uid;
        at.cx = firesAt(T);
        at.cy = T.cy;
        if (T.id == 901 || T.id == 1049) {
            at.chan = T.chan;
            at.chanStatic = T.id == 1049 && chanNotYetActive(T);
        }
        at.delay = (T.id == 1049) ? 0 : 1;
        at.toggleRoot = (T.id == 1049) ? 1 : 0;

        if (T.id == 1049 && T.togon >= 0) {
            const auto gi = byGroup.find(T.target);
            if (gi != byGroup.end())
                for (const int ou : gi->second)
                    if (!trig.count(ou)) at.tog.push_back({ou, (uint8_t)(T.togon == 1), 0.0, T.target});
        }
        struct Item {
            int group; float dx, dy; double dur; int ease; double erate;
            double lock, lockY;
            std::vector<std::pair<int, int>> remap;
            double sdelay = 0.0;
            double lmx = 1.0;
        };
        const bool rootMoves = (T.ox != 0.0 || T.oy != 0.0);
        std::vector<Item> stack{{T.target, (float)T.ox, (float)T.oy,
                                 rootMoves ? T.dur * kTicksPerSecond : 0.0,
                                 rootMoves ? T.ease : 0,
                                 rootMoves ? T.erate : 2.0,
                                 lockWindowTicks(T.lockx, T.dur),
                                 lockWindowTicks(T.locky, T.dur)}};
        if (T.lockx) stack.back().lmx = T.moveModX;
        int guard = 0;
        while (!stack.empty()) {
            if (guard++ >= 4096) { guardHit("loadAutoTriggers: the Move-chain walk", 4096, "an autonomous Move's targets were cut"); break; }
            const Item it = stack.back();
            stack.pop_back();
            const auto g = byGroup.find(it.group);
            if (g == byGroup.end()) continue;
            for (const int uid : g->second) {
                const auto t2 = trig.find(uid);
                if (t2 != trig.end()) {
                    if (t2->second.target == 0) continue;

                    if (!t2->second.spawn) continue;

                    if (T.id == 901) continue;
                    if (visualOnly(t2->second.id)) continue;
                    const double dl = it.sdelay + chainDelayS(t2->second) * kTicksPerSecond;

                    if (t2->second.id == 1049 && t2->second.togon >= 0) {
                        const int tg = remapGroup(it.remap, t2->second.target);
                        const auto gi = byGroup.find(tg);
                        if (gi != byGroup.end())
                            for (const int ou : gi->second)
                                if (!trig.count(ou))
                                    at.tog.push_back({ou, (uint8_t)(t2->second.togon == 1), dl, tg});
                    }
                    const bool moves = (t2->second.ox != 0.0 || t2->second.oy != 0.0);
                    const double d2 = t2->second.dur * kTicksPerSecond;
                    const bool longer = moves && d2 >= it.dur;
                    const double lmxNext = (lockWindowTicks(t2->second.lockx, t2->second.dur) > it.lock) ? t2->second.moveModX : it.lmx;
                    stack.push_back({remapGroup(it.remap, t2->second.target),
                                     it.dx + (float)t2->second.ox,
                                     it.dy + (float)t2->second.oy,
                                     longer ? d2 : it.dur,
                                     longer ? t2->second.ease : it.ease,
                                     longer ? t2->second.erate : it.erate,
                                     std::max(it.lock, lockWindowTicks(t2->second.lockx, t2->second.dur)),
                                     std::max(it.lockY, lockWindowTicks(t2->second.locky, t2->second.dur)),
                                     g_spawnRemap
                                         ? composeRemap(t2->second.remap, it.remap)
                                         : std::vector<std::pair<int, int>>{},
                                     dl, lmxNext});
                } else {
                    at.ctl.push_back({uid, it.dx, it.dy, it.dur, it.ease,
                                      it.erate, it.lock, it.lockY});
                    if (it.lock > 0.0) at.lockModX = it.lmx;
                }
            }
        }

        bool keepForTouch = false;
        if (g_touchOwnOff && at.ctl.empty() && T.id == 1049 && T.togon >= 0) {
            const auto gi = byGroup.find(T.target);
            if (gi != byGroup.end())
                for (const int ou : gi->second) {
                    const auto t2 = trig.find(ou);
                    if (t2 != trig.end() && t2->second.touch) {
                        keepForTouch = true;
                        break;
                    }
                }
        }

        bool keepForRotQ = false;
        if (g_rotQToggle && !g_rotQUidSet.empty())
            for (const AutoTrig::Tog& tg : at.tog)
                if (g_rotQUidSet.count(tg.uid)) { keepForRotQ = true; break; }
        if (keepForRotQ) at.rotQOnly = 1;
        if (!at.ctl.empty() || keepForTouch || keepForRotQ) out.push_back(std::move(at));
    }

    g_rotated.clear();
    g_rotSpec.clear();
    g_rotTailParts.clear();
    for (const auto& kv : trig) {
        const TrigRow& T = kv.second;
        if (T.id != 1346 || T.target == 0) continue;
        AutoTrig rot;
        rot.uid = T.uid;
        rot.cx = firesAt(T);
        rot.delay = 1;

        int centre = 0;
        if (T.center != 0) {
            const auto cg = byGroup.find(T.center);
            if (cg != byGroup.end() && cg->second.size() == 1)
                centre = cg->second.front();
        }

        int tailCentre = centre;
        bool tailOwn = T.center == 0;

        if (T.ctrCol && T.center != 0) {
            tailCentre = T.ctrObj > 0 ? T.ctrObj : 0;
            tailOwn = T.ctrObj <= 0;
        }
        RotSpec spec;
        spec.trigUid = T.uid;
        spec.centreUid = centre;
        spec.total = (double)T.t360 * 360.0 + T.deg;
        spec.durT = T.dur * kTicksPerSecond;
        spec.ease = T.ease;
        spec.erate = T.erate;
        spec.lockrot = T.lockrot;
        rot.rotTotal = spec.total;
        rot.rotDurT = spec.durT;
        rot.rotEase = spec.ease;
        rot.rotErate = spec.erate;
        rot.rotLock = T.lockrot ? 1 : 0;
        rot.rotAngleOk = T.hasAngle ? 1 : 0;

        const bool usable = T.hasAngle && centre != 0 && spec.durT > 0.0;
        const bool autonomous = (!T.touch && !T.spawn);
        std::vector<int> stack{T.target};
        int guard = 0;
        while (!stack.empty()) {
            if (guard++ >= 4096) { guardHit("loadAutoTriggers: the Rotate-chain walk", 4096, "an autonomous Rotate's targets were cut"); break; }
            const int g = stack.back();
            stack.pop_back();
            const auto it = byGroup.find(g);
            if (it == byGroup.end()) continue;
            for (const int uid : it->second) {
                const auto t2 = trig.find(uid);
                if (t2 != trig.end() && t2->second.target != 0) {

                } else {
                    g_rotated.insert(uid);

                    if (usable && uid != centre) g_rotSpec[uid] = spec;

                    if (autonomous && T.hasAngle && uid != tailCentre && (tailOwn || tailCentre != 0))
                        g_rotTailParts[uid].push_back({T.uid, tailCentre, spec.total, spec.durT, spec.erate,
                                                      spec.ease, (uint8_t)(T.lockrot ? 1 : 0), T.cx});
                    if (autonomous) {
                        TrigCtl c{};
                        c.uid = uid;

                        c.orbit = (!tailOwn && uid != tailCentre) ? 1 : 0;
                        rot.ctl.push_back(c);
                    }
                }
            }
        }
        if (autonomous && !rot.ctl.empty()) out.push_back(std::move(rot));
    }

    for (auto& kv : g_rotTailParts)
        std::stable_sort(kv.second.begin(), kv.second.end(),
                         [](const RotTailPart& a, const RotTailPart& b) {
                             return a.trigCx != b.trigCx ? a.trigCx < b.trigCx : a.trigUid < b.trigUid;
                         });

        for (const auto& kv : trig) {
            const TrigRow& T = kv.second;
            if (T.id != 1616 || T.touch || T.spawn || T.target == 0) continue;
            const auto gi = byGroup.find(T.target);
            if (gi == byGroup.end()) continue;
            AutoTrig st;
            st.uid = T.uid;
            st.cx = firesAt(T);
            st.delay = 0;
            for (const int u : gi->second) {
                const auto t2 = trig.find(u);
                if (t2 != trig.end() && t2->second.id == 901) st.stopMoves.push_back(u);
            }
            lprintf("autostop: Stop uid %d at x=%.0f halts %zu Move(s) of group %d\n", T.uid,
                        T.cx, st.stopMoves.size(), T.target);
            if (!st.stopMoves.empty()) out.push_back(std::move(st));
        }
    std::sort(out.begin(), out.end(),
              [](const AutoTrig& a, const AutoTrig& b) { return a.cx < b.cx; });
    if (nQueued)
        std::printf("trigqueue: %zu of %zu autonomous triggers fire at the x of a trigger before them in the queue\n", nQueued, out.size());
    if (!out.empty())
        std::printf("autotrig: %zu autonomous moves (first x=%.0f, last x=%.0f),"
                    " %zu uids turned by a rotate\n",
                    out.size(), out.front().cx, out.back().cx, g_rotated.size());
    if (!g_rotated.empty())
        std::printf("rotspec: %zu of %zu turned uids have a computable orbit "
                    "(centre + whole angle)\n", g_rotSpec.size(),
                    g_rotated.size());

    if (g_stopDump) {
        size_t n = 0;
        for (const auto& kv : trig) {
            const TrigRow& T = kv.second;
            if (T.id != 1616 || T.target == 0) continue;
            ++n;
            const char* how = T.touch ? "touch" : (T.spawn ? "SPAWN (not a root here)"
                                                           : "x-crossing");
            std::printf("stopdump: uid=%d at x=%.0f target=%d fired-by=%s\n",
                        T.uid, T.cx, T.target, how);
            const auto g = byGroup.find(T.target);
            if (g == byGroup.end()) { std::printf("stopdump:   (empty group)\n"); continue; }
            for (const int uid : g->second) {
                const auto t2 = trig.find(uid);
                if (t2 == trig.end()) continue;
                const TrigRow& S = t2->second;
                std::printf("stopdump:   stops uid=%d id=%d -> group %d "
                            "dur=%.3f ox=%.1f oy=%.1f fired-by=%s\n",
                            S.uid, S.id, S.target, S.dur, S.ox, S.oy,
                            S.touch ? "touch" : (S.spawn ? "spawn"
                                                         : "x-crossing"));
            }
        }
        std::printf("stopdump: %zu stop triggers in this level\n", n);
    }
    return out;
}

}
