#pragma once

#include <cstdio>
#include <set>
#include <string>
#include <tuple>
#include "dp/tickrate.hpp"
#include <atomic>
#include <cstdlib>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <cstdlib>
#include <mutex>
#include <cstdlib>
#include <unordered_map>
#include <cstdlib>
#include <unordered_set>
#include <cstdlib>
#include <vector>

namespace dp {
namespace gdev {

inline constexpr int kOrbActivated = 8;
inline constexpr int kPadActivated = 9;
inline constexpr int kGravityInverted = 10;
inline constexpr int kGravityRestored = 11;
inline constexpr int kSpiderTeleport = 18;

inline int gdEventOfType(int objType) {
    switch (objType) {
    case 3: return 0x32;
    case 4: return 0x33;
    case 5: return 0x1b;
    case 6: return 0x1a;
    case 8: return 0x2d;
    case 9: return 0x2e;
    case 10: return 0x30;
    case 0xb: return 0x22;
    case 0xc: return 0x23;
    case 0xd: return 0x25;
    case 0xe: return 0x35;
    case 0xf: return 0x36;
    case 0x10: return 0x1c;
    case 0x11: return 0x37;
    case 0x12: return 0x38;
    case 0x13: return 0x1d;
    case 0x15: return 0x3d;
    case 0x16: case 0x1f: return 0x3e;
    case 0x17: return 0x39;
    case 0x18: return 0x3a;
    case 0x1a: return 0x1e;
    case 0x1b: return 0x1f;
    case 0x1c: return 0x3b;
    case 0x1d: return 0x26;
    case 0x1e: return 0x3f;
    case 0x20: return 0x27;
    case 0x21: return 0x20;
    case 0x22: return 0x2f;
    case 0x23: return 0x24;
    case 0x24: return 0x28;
    case 0x25: return 0x29;
    case 0x26: return 0x2a;
    case 0x29: return 0x21;
    case 0x2a: return 0x34;
    case 0x2b: return 0x2b;
    case 0x2c: return 0x31;
    case 0x2e: return 0x2c;
    default: return 0;
    }
}

inline bool isModePortalType(int t) { return t == 5 || t == 6 || t == 0x10 || t == 0x13 || t == 0x1a || t == 0x1b || t == 0x21 || t == 0x29; }

inline constexpr int kDashStart = 23;
inline bool isDashRingType(int t) { return t == 0x25 || t == 0x26; }

inline bool isPadType(int t) { return t == 8 || t == 9 || t == 0xa || t == 0x22 || t == 0x2c; }

inline void eventsOfFiring(int type, int (&e)[2]) {
    e[0] = isPadType(type) ? gdEventOfType(type) : kOrbActivated;
    e[1] = isPadType(type) ? kPadActivated : gdEventOfType(type);
}

struct EvTok { int ev = 0, uid = -1, type = -1; };

inline void eventsOfFired(const std::vector<std::pair<int, int>>& fired, std::vector<EvTok>& out) {
    for (const auto& f : fired) {
        if (f.first < 1000) continue;
        const int ty = f.first - 1000;
        if (isPadType(ty)) { out.push_back({gdEventOfType(ty), f.second, ty}); out.push_back({kPadActivated, f.second, ty}); }
        else if (isModePortalType(ty)) out.push_back({gdEventOfType(ty), f.second, ty});
    }
}

inline void eventsOfRing(int uid, int type, bool& dashing, std::vector<EvTok>& out) {
    out.push_back({kOrbActivated, uid, type});
    out.push_back({gdEventOfType(type), uid, type});
    if (isDashRingType(type) && !dashing) { out.push_back({kDashStart, uid, type}); dashing = true; }
}

inline void noteOrbEvents(std::vector<EvTok>* out, int uid, int type) {
    if (!out) return;
    out->push_back({kOrbActivated, uid, type});
    out->push_back({gdEventOfType(type), uid, type});
}
inline void notePadEvents(std::vector<EvTok>* out, int uid, int type) {
    if (!out) return;
    out->push_back({gdEventOfType(type), uid, type});
    out->push_back({kPadActivated, uid, type});
}

inline std::unordered_set<int> g_supplyEventUids;
inline uint64_t g_evListened[2] = {0, 0};
inline bool evListened(int e) { return e >= 0 && e < 128 && ((g_evListened[e >> 6] >> (e & 63)) & 1ull); }

inline double g_evFromX[128];
inline void evFromReset() { for (double& v : g_evFromX) v = std::numeric_limits<double>::infinity(); }
inline void evFromLower(int e, double x) { if (e >= 0 && e < 128 && x < g_evFromX[e]) g_evFromX[e] = x; }

inline bool evHeardAt(int e, double x) { return evListened(e) && x >= g_evFromX[e]; }
inline bool evAnyListened() { return (g_evListened[0] | g_evListened[1]) != 0; }
struct EvNode { uint64_t prev = 0; long long step = 0; std::vector<int> events; };
inline std::unordered_map<uint64_t, EvNode> g_evChain;
inline std::mutex g_evChainMu;
inline uint64_t evMix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); h *= 0xff51afd7ed558ccdULL; return h ^ (h >> 31); }

inline uint64_t evDigest(uint64_t prev, long long step, const std::vector<int>& events) {
    uint64_t h = evMix(evMix(0x4556474154ULL, prev), (uint64_t)step);
    for (const int e : events) h = evMix(h, (uint64_t)(uint32_t)e);
    if (h == 0) h = 1;
    return h;
}

inline uint64_t evChainAdd(uint64_t prev, long long step, const std::vector<int>& events) {
    const uint64_t h = evDigest(prev, step, events);
    std::lock_guard<std::mutex> lk(g_evChainMu);
    EvNode& n = g_evChain[h];
    n.prev = prev; n.step = step; n.events = events;
    return h;
}

inline std::mutex g_evOwnMu;
inline std::unordered_map<uint64_t, uint64_t> g_evOwnChain, g_evOwnParent;

inline constexpr int kTapTok = 1 << 12;
inline bool g_tapFed = false;

inline bool g_evCanon = false;

inline bool g_evOrderKey = true;

inline bool g_tapCountForm = false;
inline thread_local bool g_feedCountTaps = false;

inline const int g_evOrderBreak = [] { const char* e = std::getenv("DP_EVORDERBREAK"); return !e ? 0 : e[0] == '2' ? 2 : e[0] == '3' ? 3 : 1; }();

inline bool g_evCanonCheck = false;

inline bool g_tapEdgeKey = false;

inline void tapEdgeNote(uint8_t& down, int slot, int edge) { if (g_tapEdgeKey && slot >= 0) down = (uint8_t)(edge == 1 ? down | (1u << slot) : down & ~(1u << slot)); }

inline bool g_crossPendKey = false;
inline bool g_lockXKey = false;
inline int g_lockXKeyParts = 3;

inline constexpr int kTapLag = 2;
inline int g_tapWinTicks = 0;
inline uint32_t g_tapWinMask = 0;

struct TapNearBox { double xlo, xhi, ylo, yhi; };

inline bool g_objrectsStartScale = false;
inline std::vector<TapNearBox> g_tapNear;
inline double g_tapNearPx = 0, g_tapNearPy = 0;
inline double kMaxStepPx() { return 576.0 / kTicksPerSecond; }
inline constexpr double kMaxVyStepPx = 30.0 * 0.225;

inline double g_tapPastX[8] = {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()};
inline bool tapNearXY(double x, double y) { for (const auto& b : g_tapNear) if (x >= b.xlo - g_tapNearPx && x <= b.xhi + g_tapNearPx && y >= b.ylo - g_tapNearPy && y <= b.yhi + g_tapNearPy) return true; return false; }

inline constexpr int kCollTok = 1 << 20;
inline constexpr int kCollSlots = 7;
inline constexpr uint8_t kCollUnknown = 0x80;
struct CollRect { int slot; int uid; double w, h; };
inline bool g_collFed = false;
inline std::vector<int> g_collIds;
inline std::vector<CollRect> g_collRects;
inline long long g_collAnchorT = 0;

inline uint8_t (*g_collLook)(double x, double y, double half, uint8_t prev) = nullptr;

inline double collHalf(double sizeMul, double rotDeg) { const double a = rotDeg * 3.14159265358979323846 / 180.0; return 15.0 * sizeMul * (std::fabs(std::cos(a)) + std::fabs(std::sin(a))); }

inline constexpr int kOrbTok = 1 << 24;

inline constexpr int kPickTok = 1 << 23;
inline std::vector<int> g_pickTokUids;
inline std::atomic<long long> g_pickTokMade{0};
inline bool isPickTok(int e) { return e >= kPickTok && e < kOrbTok; }

inline std::set<int> g_rootTokWant;

inline bool g_timelineForPlayer = false;
inline void rootTokMerge() {
    if (g_rootTokWant.empty()) return;
    std::set<int> all(g_pickTokUids.begin(), g_pickTokUids.end());
    all.insert(g_rootTokWant.begin(), g_rootTokWant.end());
    g_pickTokUids.assign(all.begin(), all.end());
}
inline std::vector<int> g_orbTokUids;
inline std::atomic<long long> g_orbTokMade{0};
inline bool isOrbTok(int e) { return e >= kOrbTok; }

inline const int g_orbDbgUid = [] { const char* e = std::getenv("TSORBDBG"); return e ? std::atoi(e) : -1; }();
inline void orbDbgOnce(const char* what, int uid, long long t, int extra) {
    static std::mutex mu; static std::set<std::tuple<std::string, int, long long>> seen;
    std::lock_guard<std::mutex> lk(mu);
    if (seen.insert({what, uid, t}).second) std::fprintf(stderr, "orbdbg %s uid %d t %lld (%d)\n", what, uid, t, extra);
}
inline bool isCollTok(int e) { return e >= kCollTok && e < kPickTok; }
inline bool isTapTok(int e) { return e >= kTapTok && e < kCollTok; }
inline bool evChainOn() { return evAnyListened() || g_tapFed || g_collFed || !g_orbTokUids.empty() || !g_pickTokUids.empty(); }

inline bool g_levelMayGoBack = true;
inline void evChainReset() { { std::lock_guard<std::mutex> lk2(g_evOwnMu); g_evOwnChain.clear(); g_evOwnParent.clear(); } std::lock_guard<std::mutex> lk(g_evChainMu); g_evChain.clear(); g_evListened[0] = g_evListened[1] = 0; evFromReset(); g_tapFed = false; g_orbTokUids.clear(); g_orbTokMade.store(0); g_pickTokUids.clear(); g_pickTokMade.store(0); g_collFed = false; g_collIds.clear(); g_collRects.clear(); g_collAnchorT = 0; g_collLook = nullptr; g_tapWinTicks = 0; g_tapWinMask = 0; g_levelMayGoBack = true; for (double& p : g_tapPastX) p = std::numeric_limits<double>::infinity(); }

}
}
