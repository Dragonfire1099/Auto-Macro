#pragma once
#include "dp/tickrate.hpp"
#include <fstream>
#include <sstream>
#include <string>
#include <memory>
#include <vector>
#include "dp/speed.hpp"
#include "dp/trigshadow.hpp"
#include "dp/trigevent_togstate.hpp"

namespace dp {

struct DeadBand { double x0, x1; int mode; double y0, y1; };
inline std::vector<DeadBand> g_deadBands;

constexpr double kFF2069 = 0.159;

constexpr double kForceGDiv = 0.9601;

constexpr double kForceUnitShip = 0.1058;
constexpr double kForceUnitUfo = 0.1305;

struct ForceUnit { double v; float c = 0.f; };

inline ForceUnit forceUnitFor(uint8_t mode, float ) {
    const double g = std::fabs(cubePhysFor(1.29825f).g);
    switch (mode) {
        case 0: return {g / kForceGDiv};
        case 1: return {kForceUnitShip, 0.47f};
        case 2: return {g * 0.6 / kForceGDiv};
        case 3: return {kForceUnitUfo, 0.58f};
        case 4: return {0.0};

        case 5: return {g * 0.9 / kForceGDiv};
        case 6: return {g * 0.6 / kForceGDiv};
        case 7: return {g * 0.4 / kForceGDiv};
        default: return {0.0};
    }
}
struct ModRow { int t; float cx, cy; uint8_t on = 1; };
struct ForceBox {
    double cx, cy, hw, hh;
    double force;
    int uid = -1;
    int fid = 0;

    double dirY = 1.0;

    std::vector<std::pair<int, uint8_t>> onT;

    std::vector<ModRow> live;
};

inline bool g_forceBoxOn = true;
inline bool forceBoxOnAt(const ForceBox& fb, long long t) {
    if (!g_forceBoxOn || t < 0 || fb.onT.empty()) return true;
    const long long r = t - 1;
    uint8_t on = fb.onT.front().second;
    for (const auto& c : fb.onT) {
        if (c.first > r) break;
        on = c.second;
    }
    return on != 0;
}
inline std::vector<ForceBox> g_forceBoxes;

inline std::string g_forceIdsPath;
struct ForceField {
    double cx, cy, R;
    int dir;
    int uid = -1;
    double force = 0.0;
    double dirY = 1.0;
    bool constLaw = false;
    int fid = 0;

    std::vector<int> liveT;
    std::vector<float> liveX, liveY;
    std::vector<uint8_t> liveOn;
};
inline std::vector<ForceField> g_forceFields;
inline int g_forceCircles = 0;
inline void applyForceIds(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        std::printf("forceids: cannot read %s\n", path.c_str());
        return;
    }
    std::string line;
    std::getline(in, line);
    std::vector<std::string> hdr;
    {
        std::stringstream ss(line);
        std::string c;
        while (std::getline(ss, c, ',')) hdr.push_back(c);
    }
    int iu = -1, ifd = -1, irel = -1, irng = -1;
    for (int k = 0; k < (int)hdr.size(); ++k) {
        if (hdr[k] == "uid") iu = k;
        if (hdr[k] == "forceid") ifd = k;
        if (hdr[k] == "relative") irel = k;
        if (hdr[k] == "range") irng = k;
    }
    if (iu < 0 || ifd < 0) {
        std::printf("forceids: %s has no uid/forceid column\n", path.c_str());
        return;
    }
    int set = 0;
    while (std::getline(in, line)) {
        std::vector<std::string> f;
        std::stringstream ss(line);
        std::string c;
        while (std::getline(ss, c, ',')) f.push_back(c);
        if ((int)f.size() <= std::max(iu, ifd)) continue;
        const int uid = std::atoi(f[iu].c_str());
        const int fid = std::atoi(f[ifd].c_str());
        for (auto& fb : g_forceBoxes)
            if (fb.uid == uid) { fb.fid = fid; if (fid > 0) ++set; }

        if (irel >= 0 && irng >= 0 && (int)f.size() > std::max(irel, irng))
            for (auto& ff : g_forceFields)
                if (ff.uid == uid) {
                    ff.fid = fid;
                    ff.constLaw = std::atof(f[irel].c_str()) == 0.0 && std::atof(f[irng].c_str()) == 0.0;

                    std::printf("forcecircle: uid %d R=%.3f m_force=%.3f dirY=%.3f %s\n", uid, ff.R, ff.force,
                                ff.dirY, ff.constLaw ? "constant push" : "range/target - left to the field");
                }
    }
    g_forceCircles = 0;
    for (const auto& ff : g_forceFields) g_forceCircles += ff.constLaw ? 1 : 0;
    std::printf("forceids: %d box(es) carry a force ID\n", set);
}
inline double forceFieldAccAt(double x, double y, double pHalf);

struct TimeWarp { double cx, mod; int chan = 0; };
inline std::vector<TimeWarp> g_timeWarps;

inline bool g_warpOffChan = false;
inline double timeWarpAt(double x, int ch = -1) {
    double m = 1.0;
    for (const auto& w : g_timeWarps) {
        if (w.cx > x) break;
        if (ch >= 0 && w.chan != ch) continue;
        m = w.mod;
    }

    return (m > 1.0) ? 1.0 : m;
}

inline int g_canonOrder = 0;

struct CanonStat {
    long long layers = 0, states = 0, tiePairs = 0, tieDiff = 0;
    long long wordDiff[128] = {};
    ~CanonStat() { if (layers) std::printf("canonorder: mode %d, %lld layers sorted, %lld states, %lld adjacent equal pairs, %lld of them differ in their bytes\n", g_canonOrder, layers, states, tiePairs, tieDiff);
        if (layers) for (int w = 0; w < 128; ++w) if (wordDiff[w] * 20 >= tiePairs && wordDiff[w] > 0) std::printf("canonorder: tie pairs differ at byte offset %d (4-byte word): %lld of %lld\n", w * 4, wordDiff[w], tiePairs); }
};
inline CanonStat g_canonStat;

inline std::string g_layerDigest2Path;
inline std::string g_layerDigest2Name;
inline std::FILE* g_layerDigest2File = nullptr;

inline bool layerDigestCall(long long t0) { static const char* e = std::getenv("LAYERDIGEST_T0"); return !e || t0 == std::atoll(e); }
inline std::string layerDigestName(const std::string& base, long long t0, int& n) { static const bool seq = std::getenv("LAYERDIGEST_SEQ") != nullptr; return seq ? base + ".t" + std::to_string(t0) + ".c" + std::to_string(++n) : base; }
inline long long g_ld2LastT = -1, g_ld2Rung = 0;
inline std::vector<long long> g_layerBytes2T;
inline std::string g_layerDigestPath;
inline std::FILE* g_layerDigestFile = nullptr;
inline long long g_ldLastT = -1, g_ldRung = 0;

inline int g_worldKey = 0;

inline int g_togTrace = 0;
struct WorldKeyStat {
    struct B { long long layers = 0, states = 0, k = 0, kd = 0, maxExtra = 0; };
    std::map<long long, B> b, cb;
    long long layers = 0, states = 0, k = 0, kd = 0, maxExtra = 0, layersSplit = 0;
    long long candGroups = 0, candK = 0, candKD = 0, candMaxExtra = 0, candGroupsSplit = 0;
    ~WorldKeyStat() {
        if (!layers && !candGroups) return;
        std::printf("worldkey: CANDIDATES (children of a group before its dedupe): %lld groups; distinct dedupe keys %lld, with the camera summary %lld (x%.4f); a group gains at most %lld, %lld groups gain any\n", candGroups, candK, candKD, candK ? (double)candKD / (double)candK : 0.0, candMaxExtra, candGroupsSplit);
        for (const auto& kv : cb) std::printf("worldkey: candidates bucket t=%lld..%lld: %lld groups, keys %lld, with camera summary %lld (x%.4f), max gain %lld\n", kv.first * 2000, kv.first * 2000 + 1999, kv.second.layers, kv.second.k, kv.second.kd, kv.second.k ? (double)kv.second.kd / (double)kv.second.k : 0.0, kv.second.maxExtra);
        std::printf("worldkey: SURVIVORS (the frontier after the old dedupe, a sample): %lld layers, %lld states; distinct dedupe keys %lld, with the camera summary %lld (x%.4f); a layer gains at most %lld, %lld layers gain any\n", layers, states, k, kd, k ? (double)kd / (double)k : 0.0, maxExtra, layersSplit);
        for (const auto& kv : b) std::printf("worldkey: survivors bucket t=%lld..%lld: %lld layers, %lld states, dedupe keys %lld, with camera summary %lld (x%.4f), max gain %lld\n", kv.first * 2000, kv.first * 2000 + 1999, kv.second.layers, kv.second.states, kv.second.k, kv.second.kd, kv.second.k ? (double)kv.second.kd / (double)kv.second.k : 0.0, kv.second.maxExtra);
    }
};inline WorldKeyStat g_worldKeyStat;

struct BandPairStat {
    bool on = false;
    long long groups = 0, kids = 0, d1 = 0, d2 = 0, groupsWithExtra = 0, maxExtra = 0;
    ~BandPairStat() {
        if (!on || !groups) return;
        std::printf("bandpairs: %lld groups, %lld children before the dedupe, distinct (key, bandProgress) %lld, distinct (key, bandProgress, raw bandAnim) %lld -> %lld pair(s) the raw byte tells apart (%lld groups, largest %lld in one)\n",
                    groups, kids, d1, d2, d2 - d1, groupsWithExtra, maxExtra);
    }
};
inline BandPairStat g_bandPair;

struct WorldTreeStat {
    struct B { long long layers = 0, states = 0, g = 0, w = 0, p = 0, maxStatesPerWorld = 0, maxGroupsPerWorld = 0; };
    bool on = false;
    std::map<long long, B> b;

    long long cGroups = 0, cK = 0, cKW = 0, cKF = 0, cGroupsMismatch = 0;
    ~WorldTreeStat() {
        if (on && cGroups) std::printf("worldtree2: %lld groups, children before the dedupe: distinct keys without the world %lld, distinct (world, key) %lld, distinct flat keys (world xor key) %lld -> the world splits %lld; (world, key) vs flat differ in %lld group(s) (by %lld)\n", cGroups, cK, cKW, cKF, cKW - cK, cGroupsMismatch, cKW - cKF);
        if (!on || b.empty()) return;
        for (const auto& kv : b) {
            const B& x = kv.second;
            if (!x.layers) continue;
            std::printf("worldtree: bucket t=%lld..%lld: %lld layers, %.1f states a layer, groups %.2f, worlds %.2f, (group, world) pairs %.2f, groups per world %.2f (max %lld), worlds per group %.2f, most states in one world %lld\n",
                        kv.first * 2000, kv.first * 2000 + 1999, x.layers, (double)x.states / (double)x.layers, (double)x.g / (double)x.layers, (double)x.w / (double)x.layers, (double)x.p / (double)x.layers,
                        x.w ? (double)x.p / (double)x.w : 0.0, x.maxGroupsPerWorld, x.g ? (double)x.p / (double)x.g : 0.0, x.maxStatesPerWorld);
        }
    }
};
inline WorldTreeStat g_worldTree;inline int g_canonShuffle = 0;

inline double rawTimeWarpAt(double x, int ch = -1) {
    double m = 1.0;
    for (const auto& w : g_timeWarps) {
        if (w.cx > x) break;
        if (ch >= 0 && w.chan != ch) continue;
        m = w.mod;
    }
    return m;
}

struct TpForce {
    uint8_t fm = 0;
    float f = 0.f, ang = 0.f, rmod = 0.f, rmin = 0.f, rmax = 0.f;
};

inline bool g_tpExitRot = true;
struct TpExitRot { int a; double total, durT, erate; int ease; };
inline std::unordered_map<int, std::vector<TpExitRot>> g_tpExitRots;

inline bool g_tpExitMove = true;

inline bool g_pcSpawn = true;
inline std::atomic<long long> g_pcSpawnFiredN{0};

struct TpExitMove { int a; float dx, dy; double durT; int ease; double erate; };
inline std::unordered_map<int, std::vector<TpExitMove>> g_tpExitMoves;

struct TpTrig {
    double cx, tx, ty;
    uint8_t ignX, ignY, grav;
    int uid;
    TpForce force{};
    int backIdx = -1;
    int chan = 0;
    bool spawned = false;
};

inline bool g_tpBack = true;
inline std::vector<double> g_tpBackHi;
inline double g_startXhi = std::nan("");
inline double crossXOf(double x, uint8_t back) {
    return (back && back <= g_tpBackHi.size()) ? std::max(x, g_tpBackHi[back - 1]) : x;
}

inline uint8_t tpBackAfter(uint8_t back, int idx) {
    if (idx < 0 || idx + 1 > 255) return back;
    if (back && back <= g_tpBackHi.size() && g_tpBackHi[back - 1] >= g_tpBackHi[(size_t)idx]) return back;
    return (uint8_t)(idx + 1);
}

inline std::unordered_map<int, int> g_tpBackObj;
inline int tpBackObjIdx(int uid) {
    const auto it = g_tpBackObj.find(uid);
    return it == g_tpBackObj.end() ? -1 : it->second;
}

inline int tpBackIdx(double hi) {
    for (size_t i = 0; i < g_tpBackHi.size(); ++i)
        if (g_tpBackHi[i] == hi) return (int)i;
    if (g_tpBackHi.size() >= 254) return -1;
    g_tpBackHi.push_back(hi);
    return (int)g_tpBackHi.size() - 1;
}
inline std::vector<TpTrig> g_tpTrigs;
inline std::vector<TpTrig> g_tpSpawned;

inline bool g_tpTouch = true;
struct TpTouchBox {
    double cx, cy, hw, hh;
    TpTrig t;
    int boxUid;
    bool event = false;
    bool turned = false;
    double thw = 0.0, thh = 0.0, trot = 0.0;
};
inline std::vector<TpTouchBox> g_tpTouchBoxes;
struct EventFire {
    std::vector<int> events;
    double listenX;
    uint8_t grav;
    int idx;
};
inline std::vector<EventFire> g_eventFires;

struct GravTrig {
    double cx, mod;
    int uid;
    int chan = -1;
};

inline int g_gravAnchorChan = -1;
inline int g_gravAnchorRev = 0;
inline double g_gravAnchorX = std::nan("");
inline std::vector<GravTrig> g_gravTrigs;

inline std::vector<GravTrig> g_gravTrigs2;
inline double gravMod2At(double x) {
    double m = 1.0;
    for (const auto& g : g_gravTrigs2) {
        if (g.cx > x) break;
        m = g.mod;
    }
    return m;
}
struct GravSpawned {
    double mod;
    int uid;
    double cx = 0.0;
};
inline std::vector<GravSpawned> g_gravSpawned;

inline bool g_gravTouch = true;
struct GravTouchBox {
    double cx, cy, hw, hh, mod;
    int uid;
    int ringUid = -1;

    std::vector<int> offBits;
    int gpl = 0;
};
inline std::vector<GravTouchBox> g_gravTouchBoxes;
inline double g_startGmod = std::nan("");

struct GravOff {
    uint32_t off = 0, on = 0;
    std::vector<std::pair<double, uint8_t>> autoTog;
};
inline std::unordered_map<int, GravOff> g_gravOff;
inline bool gravDisabled(int uid, double x, uint32_t trigWord) {
    if (g_gravOff.empty()) return false;
    const auto it = g_gravOff.find(uid);
    if (it == g_gravOff.end()) return false;
    int net = 0;
    for (uint32_t m = trigWord & it->second.off; m; m &= m - 1) ++net;
    for (uint32_t m = trigWord & it->second.on; m; m &= m - 1) --net;
    for (const auto& a : it->second.autoTog) if (a.first <= x) net += a.second ? -1 : 1;
    return net > 0;
}
inline double gravModOf(double x, uint8_t touch, uint32_t trigWord = 0) {
    double m = 1.0, last = -1e300;
    for (const auto& g : g_gravTrigs) {
        if (g.cx > x) break;
        if (gravDisabled(g.uid, x, trigWord)) continue;
        m = g.mod;
        last = g.cx;
    }
    if (touch && touch <= g_gravTouchBoxes.size()) {
        const GravTouchBox& b = g_gravTouchBoxes[touch - 1];
        if (last < b.cx - b.hw) m = b.mod;
    }
    return m;
}

inline bool g_gravRevTurn = false;
inline thread_local double t_gravRevTurnX = std::nan("");
inline double gravModOfCh(double x, uint8_t touch, int chan, bool rev, uint32_t trigWord = 0) {
    if (chan < 0) return gravModOf(x, touch, trigWord);
    double m = gravModOf(x, 0, trigWord), last = -1e300;
    bool found = false;
    if (chan == g_gravAnchorChan && (rev ? 1 : 0) == g_gravAnchorRev && !std::isnan(g_startGmod) && !std::isnan(g_gravAnchorX)) {

        m = g_startGmod; found = true;
        if (!rev) {
            for (const auto& g : g_gravTrigs) {
                if (g.cx > x) break;
                if (g.cx <= g_gravAnchorX || (g.chan >= 0 && g.chan != chan) || gravDisabled(g.uid, x, trigWord)) continue;
                m = g.mod; last = g.cx;
            }
        } else {
            for (const auto& g : g_gravTrigs) {
                if (g.cx < x) continue;
                if (g.cx >= g_gravAnchorX) break;
                if ((g.chan >= 0 && g.chan != chan) || gravDisabled(g.uid, x, trigWord)) continue;
                m = g.mod; last = g.cx;
                break;
            }
        }
    } else if (!rev) {
        for (const auto& g : g_gravTrigs) {
            if (g.cx > x) break;
            if ((g.chan >= 0 && g.chan != chan) || gravDisabled(g.uid, x, trigWord)) continue;
            m = g.mod; last = g.cx; found = true;
        }
    } else {
        for (const auto& g : g_gravTrigs) {
            if (g.cx < x) continue;
            if (g_gravRevTurn && !std::isnan(t_gravRevTurnX) && g.cx > t_gravRevTurnX) break;
            if ((g.chan >= 0 && g.chan != chan) || gravDisabled(g.uid, x, trigWord)) continue;
            m = g.mod; last = g.cx; found = true;
            break;
        }
    }
    if (!found) return gravModOf(x, touch, trigWord);
    if (touch && touch <= g_gravTouchBoxes.size()) {
        const GravTouchBox& b = g_gravTouchBoxes[touch - 1];
        if (last < b.cx - b.hw) m = b.mod;
    }
    return m;
}

constexpr int kFollowYSlots = 2;
struct DynSample;
struct FollowY {
    double cx;
    int uid, group;
    double k, offset, maxStep;
    double durTicks;
    double endX;
    int slot;
    double y0ref;
    int refUid;
    long long tAct = -1;

    bool touch = false;
    double tcx = 0.0, tcy = 0.0, thw = 15.0, thh = 15.0;

    std::vector<std::pair<int, double>> objs;

    std::vector<size_t> boxes;
    const std::vector<DynSample>* refRec = nullptr;

    std::vector<std::pair<double, double>> boxYh;
    double boxPastX = -1e300;
};

inline bool g_followKey = false;
inline std::vector<FollowY> g_followYs;
inline std::vector<int> g_followCellStickyUids;

inline int followOwner(int slot, double x) {
    int o = -1;
    for (size_t i = 0; i < g_followYs.size(); ++i) {
        if (g_followYs[i].cx > x) break;
        if (g_followYs[i].slot == slot) o = (int)i;
    }
    return o;
}

struct FollowRef {
    uint8_t win;
    uint32_t idx;
    uint16_t cmd;
    double y0;
};

inline std::vector<std::pair<int, double>> g_followSecObjs;
constexpr uint16_t kFollowSecCmd = 0xFFFF;

inline std::vector<std::pair<int, double>> g_bigSecObjs;
constexpr uint16_t kBigSecCmd = 0xFFFE;

inline std::vector<std::pair<int, double>> g_bigSecDyn;
constexpr uint16_t kBigSecDynCmd = 0xFFFD;

constexpr double kBigSecHalf = 70.0;

constexpr double kBandBase = 270.0;

struct ZoomTrig { double cx, target, durTicks, rate; int ease; std::shared_ptr<const std::vector<float>> frac; };
inline std::vector<ZoomTrig> g_zoomTrigs;

inline void buildZoomFrac(ZoomTrig& z) {
    z.frac.reset();
    if (z.durTicks <= 0.0 || z.durTicks > 1.0e6) return;
    const float dur = (float)(z.durTicks / kTicksPerSecond), sec = 1.0f / kTicksPerSecondF;
    auto v = std::make_shared<std::vector<float>>();
    v->push_back(0.0f);
    float el = 0.0f;
    for (size_t e = 1; e <= (size_t)z.durTicks + 4; ++e) {
        el += sec;
        const float u = el < dur ? el / dur : 1.0f;
        v->push_back(z.ease > 0 ? gdtrig::eased(u, z.ease, (float)z.rate) : u);
        if (el >= dur) break;
    }
    z.frac = std::move(v);
}

inline double camScaleAt(double x, double dx, long long t = -1);
inline std::unique_ptr<std::atomic<long long>[]> g_zoomCrossT;
inline size_t g_zoomCrossN = 0;
constexpr long long kZoomCrossUnknown = -(1LL << 62);
inline void zoomCrossReset(size_t n) {
    g_zoomCrossT.reset(n ? new std::atomic<long long>[n] : nullptr);
    g_zoomCrossN = n;
    for (size_t i = 0; i < n; ++i) g_zoomCrossT[i].store(kZoomCrossUnknown, std::memory_order_relaxed);
}

struct FlipHeadBox {
    double cx, cy, hw, hh;
    int uid = -1;

    std::vector<ModRow> live;

    bool sup = false;

    bool rides = false;
    int rideT0 = -1, rideT1 = -1;
};
inline std::vector<FlipHeadBox> g_flipHeadBoxes;

inline std::vector<FlipHeadBox> g_nojumpBoxes;

inline void flipHeadAt(const FlipHeadBox& b, int t, double& cx, double& cy) {
    cx = b.cx;
    cy = b.cy;
    if (b.live.empty()) return;
    size_t lo = 0, hi = b.live.size();
    while (lo < hi) {
        const size_t m = lo + (hi - lo) / 2;
        if (b.live[m].t <= t) lo = m + 1; else hi = m;
    }
    if (lo == 0) return;
    cx = (double)b.live[lo - 1].cx;
    cy = (double)b.live[lo - 1].cy;
}

template <class Box> inline int rideStage(const Box& b, int t) {
    if (!b.rides || b.rideT0 < 0) return 0;
    if (t < b.rideT0) return 0;
    return t <= b.rideT1 ? 1 : 2;
}

struct ArmBox {
    double cx, cy, hw, hh;
    int uid = -1;
    std::vector<ModRow> live;
    bool sup = false;
    bool rides = false;
    int rideT0 = -1, rideT1 = -1;
};
inline std::vector<ArmBox> g_armBoxes;
inline void armBoxAt(const ArmBox& b, int t, double& bx, double& by) {
    bx = b.cx;
    by = b.cy;
    if (b.live.empty()) return;
    size_t lo = 0, hi = b.live.size();
    while (lo < hi) {
        const size_t m = lo + (hi - lo) / 2;
        if (b.live[m].t <= t) lo = m + 1; else hi = m;
    }
    if (lo > 0) {
        bx = (double)b.live[lo - 1].cx;
        by = (double)b.live[lo - 1].cy;
    }
}

struct SlideBox {
    double cx, cy, hw, hh;
    int uid = -1;
    std::vector<ModRow> live;
    std::vector<uint8_t> liveOn;
    bool sup = false;
};
inline std::vector<SlideBox> g_slideBoxes;

struct PressRing {
    double cx, cy, hw, hh;
    int uid = -1;
    uint8_t multiAct = 0;
    std::vector<int> liveT;
    std::vector<float> liveX, liveY;
    std::vector<uint8_t> liveOn;
    uint8_t sup = 0;
    std::vector<float> liveHw, liveHh;
    std::vector<float> liveRot;
    bool shadowMover() const { return liveT.size() > 1 || sup; }
};
inline std::vector<PressRing> g_pressRings;

inline long pressRingRow(const PressRing& r, long long t) {
    size_t lo = 0, hi = r.liveT.size();
    while (lo < hi) {
        const size_t m = lo + (hi - lo) / 2;
        if ((long long)r.liveT[m] <= t) lo = m + 1; else hi = m;
    }
    return (long)lo - 1;
}

inline bool pressRingOnAt(int uid, long long t) {
    if (uid < 0) return true;
    for (const auto& r : g_pressRings) {
        if (r.uid != uid) continue;
        if (r.liveT.empty()) return true;
        const long k = pressRingRow(r, t);
        return k < 0 || r.liveOn[(size_t)k] != 0;
    }
    return true;
}

struct DashStopBox { double cx, cy, hw, hh; };
inline std::vector<DashStopBox> g_dashStopBoxes;
struct CtrlTouchBox { double cx, cy, hw, hh; int uid; uint8_t on; uint8_t holdOff = 0;
                      uint8_t turned = 0; float g[8] = {0, 0, 0, 0, 0, 0, 0, 0}; };
inline std::vector<CtrlTouchBox> g_ctrlTouchBoxes;

struct PcTrig { double cx; int uid; };
struct PcTouchBox { double cx, cy, hw, hh; int uid; };
inline std::vector<PcTrig> g_pcTrigs;
inline std::vector<PcTouchBox> g_pcTouchBoxes;

struct RevTrig { double cx; int uid; int backIdx = -1; };
inline std::vector<RevTrig> g_revTrigs;

struct RevTouchBox { double cx, cy, hw, hh; int uid; };
inline std::vector<RevTouchBox> g_revTouchBoxes;

inline bool nearCtrlHoldBox(double x) {
    for (const CtrlTouchBox& b : g_ctrlTouchBoxes)
        if (b.holdOff && x >= b.cx - b.hw - 30.0 && x <= b.cx + b.hw + 15.0) return true;
    return false;
}

}
