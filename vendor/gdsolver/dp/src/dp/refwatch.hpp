#pragma once

#include <cstring>
#include <map>

#include "dp/frames.hpp"
#include "dp/state.hpp"

namespace dp {

struct RefRow {
    double y = 0.0, vy = 0.0, x = 0.0;
    int mode = -1;

    int act = -1;
    int flip = -1;

    int frame = -1;
    int dead = -1;

    uint64_t key = 0;
    bool haveKey = false;
    bool have = false;
};

inline std::string slDiffNames(const gdcol::ShadowLite& a, const gdcol::ShadowLite& b) {
    std::string s;
    char buf[48];
    int k = 0;
    for (const gdcol::SlRange& r : gdcol::kSlRanges)
        for (size_t o = r.lo; o < r.hi; o += 4, ++k)
            if (a.w[k] != b.w[k]) { std::snprintf(buf, sizeof buf, " +0x%zx(%08x>%08x)", o, a.w[k], b.w[k]); s += buf; }
    auto list = [&](const char* name, const int32_t* x, const int32_t* y, int nx, int ny) {
        if (nx != ny || std::memcmp(x, y, sizeof(int32_t) * (size_t)std::max(0, std::min(nx, ny))) != 0) { s += " "; s += name; }
    };
    list("gate", a.gate, b.gate, a.nGate, b.nGate); list("used", a.used, b.used, a.nUsed, b.nUsed); list("arr", a.arr, b.arr, a.nArr, b.nArr);
    list("now", a.now, b.now, a.nNow, b.nNow); list("ever", a.ever, b.ever, a.nEver, b.nEver); list("act", a.act, b.act, a.nAct, b.nAct);
    list("fired", a.fired, b.fired, a.nFired, b.nFired);
#define SLD(m) if (std::memcmp(&a.m, &b.m, sizeof a.m) != 0) { s += " "; s += #m; }
    SLD(layerTime) SLD(everW) SLD(pruneW) SLD(dashRot) SLD(dashElapsed) SLD(dashSpinRate) SLD(pendingSpeed) SLD(rng) SLD(lyCentre) SLD(lyHeight) SLD(lyLastPortalY) SLD(lyW764) SLD(lyFlipAmt) SLD(lyFlipFrom) SLD(lyFlipTo)
    SLD(lyFlipEl) SLD(lyLastMode) SLD(lyLastPortalUid) SLD(flags) SLD(flags2) SLD(hold) SLD(frameSteps) SLD(prevFrameSteps) SLD(ly) SLD(ly2) SLD(seedId0) SLD(seedId1)
#undef SLD
    return s.empty() ? " (none)" : s;
}

inline bool g_refAdoptSl = false;
inline bool slDiffBenign(const gdcol::ShadowLite& a, const gdcol::ShadowLite& b, std::string& names) {
    int k = 0;
    bool ok = true;
    char buf[40];
    for (const gdcol::SlRange& r : gdcol::kSlRanges)
        for (size_t o = r.lo; o < r.hi; o += 4, ++k) {
            if (a.w[k] == b.w[k]) continue;
            const bool benign = o == 0x38 || o == 0x3c || o == 0x4d4 || o == 0xa9c || o == 0xa10 || o == 0xabc || o == 0xb40 || o == 0x990 || (o == 0x98c && ((a.w[k] ^ b.w[k]) & 0x00ffffffu) == 0);
            std::snprintf(buf, sizeof buf, " +0x%zx", o);
            names += buf;
            if (!benign) ok = false;
        }

    auto same = [&](const int32_t* x, const int32_t* y, int nx, int ny) { return nx == ny && std::memcmp(x, y, sizeof(int32_t) * (size_t)std::max(0, nx)) == 0; };
    if (!same(a.gate, b.gate, a.nGate, b.nGate) || !same(a.used, b.used, a.nUsed, b.nUsed) || !same(a.arr, b.arr, a.nArr, b.nArr) || !same(a.now, b.now, a.nNow, b.nNow)
        || !same(a.ever, b.ever, a.nEver, b.nEver) || !same(a.act, b.act, a.nAct, b.nAct) || !same(a.fired, b.fired, a.nFired, b.nFired)) ok = false;
    if (std::memcmp(&a.layerTime, &b.layerTime, sizeof a.layerTime) != 0 || a.flags != b.flags || a.flags2 != b.flags2 || a.hold != b.hold || a.frameSteps != b.frameSteps || a.ly != b.ly || a.ly2 != b.ly2
        || a.rng != b.rng || a.dashRot != b.dashRot || a.dashElapsed != b.dashElapsed || a.dashSpinRate != b.dashSpinRate || a.pendingSpeed != b.pendingSpeed || a.everW != b.everW || a.pruneW != b.pruneW) ok = false;
    return ok;
}

inline bool g_refWatch = false;
inline std::map<long long, RefRow> g_refRows;

inline double g_refEps = 0.01;

inline bool g_traceState = false;

inline double g_refDriftVy = 0.0;
inline double g_refDriftY = 0.0;
inline int g_refParent = -1;

inline int g_refKidFate[2] = {-1, -1};
inline const char* g_refKidWhy[2] = {"", ""};
inline uint64_t g_refKidKey[2] = {0, 0};
inline State g_refKidState[2]{};
inline long long g_refLostAt = -1;

inline bool g_rjOn = false;
inline std::map<long long, RefRow> g_rjRows;
inline long long g_rjAfter = -1;
inline long long g_rjFirst[3] = {-1, -1, -1};
inline int g_rjMode[3] = {-1, -1, -1};
inline long long g_rjLayers = 0, g_rjLayersNear[3] = {0, 0, 0};
inline uint32_t g_rjOldNode = 0xffffffffu;

inline bool g_rjUse = false;

inline long long g_rejoinProbe = 5;
inline thread_local bool t_rejoinRetry = false;
inline bool g_rjFull = false;
inline long long g_rjJoinT = -1;

struct RejoinCallNote { long long refusedN = 0, refusedT = -1, refusedDieT = -1, shortN = 0, shortT = -1, shortEndT = -1; };
inline RejoinCallNote g_rjCall;

inline bool loadTraceInto(const char* path, std::map<long long, RefRow>& rows);
inline bool loadRefTrace(const char* path) { return loadTraceInto(path, g_refRows); }
inline bool loadTraceInto(const char* path, std::map<long long, RefRow>& rows) {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    if (!std::getline(f, line)) return false;
    std::vector<std::string> cols;
    {
        std::stringstream ss(line);
        std::string c;
        while (std::getline(ss, c, ',')) cols.push_back(c);
    }
    auto col = [&](const char* name) -> int {
        for (size_t i = 0; i < cols.size(); ++i)
            if (cols[i] == name) return (int)i;
        return -1;
    };
    const int cT = col("tick"), cX = col("x"), cY = col("y"),
              cV = col("vy"), cM = col("mode"), cA = col("act"),
              cF = col("flip"), cFr = col("frame"), cD = col("dead"), cK = col("key");

    const int cSv = col("svy"), cSf = col("sflip");
    if (cT < 0 || cY < 0 || cV < 0) return false;
    while (std::getline(f, line)) {
        std::vector<std::string> v;
        std::stringstream ss(line);
        std::string c;
        while (std::getline(ss, c, ',')) v.push_back(c);
        if ((int)v.size() <= cT) continue;
        RefRow r;
        r.have = true;
        r.y = std::atof(v[(size_t)cY].c_str());
        r.vy = std::atof(v[(size_t)cV].c_str());
        r.x = cX >= 0 && (int)v.size() > cX ? std::atof(v[(size_t)cX].c_str()) : 0.0;
        r.mode = cM >= 0 && (int)v.size() > cM ? std::atoi(v[(size_t)cM].c_str()) : -1;
        r.act = cA >= 0 && (int)v.size() > cA ? std::atoi(v[(size_t)cA].c_str()) : -1;
        r.flip = cF >= 0 && (int)v.size() > cF ? std::atoi(v[(size_t)cF].c_str()) : -1;
        r.frame = cFr >= 0 && (int)v.size() > cFr ? std::atoi(v[(size_t)cFr].c_str()) : -1;
        r.dead = cD >= 0 && (int)v.size() > cD ? std::atoi(v[(size_t)cD].c_str()) : -1;
        if (cSv >= 0 && (int)v.size() > cSv) r.vy = std::atof(v[(size_t)cSv].c_str());
        if (cSf >= 0 && (int)v.size() > cSf) r.flip = std::atoi(v[(size_t)cSf].c_str());
        if (cK >= 0 && (int)v.size() > cK && !v[(size_t)cK].empty()) {
            r.key = std::strtoull(v[(size_t)cK].c_str(), nullptr, 10);
            r.haveKey = true;
        }
        rows[std::atoll(v[(size_t)cT].c_str())] = r;
    }
    return !rows.empty();
}

inline void refWorldOf(const State& s, double& wy, double& wvy) {
    wy = (double)s.y;
    wvy = (double)s.vy;
    if (s.frame & 3) {
        double wx = 0.0;
        fromFrame((int)s.frame, (double)s.xAbs, (double)s.y, wx, wy);
        if (s.frame == 3) wvy = -wvy;
    }
}

inline bool refMatches(const State& s, const RefRow& r) {
    if (!r.have) return false;
    if (r.mode >= 0 && (int)s.mode != r.mode) return false;
    if (r.flip >= 0 && (int)s.flip != r.flip) return false;
    if (r.frame >= 0 && (int)s.frame != r.frame) return false;

    double wy = (double)s.y, wvy = (double)s.vy;
    if (r.frame < 0) refWorldOf(s, wy, wvy);
    return std::fabs(wy - r.y) <= g_refEps
        && std::fabs(wvy - r.vy) <= g_refEps;
}

constexpr long long kRjWindow = 3000;
constexpr int kRjWalks = 4;

inline bool rejoinTailReaches(long long join, double goalX, long long callEndT, long long* endT = nullptr, double* endX = nullptr) {
    long long k = join;
    const RefRow* last = nullptr;
    for (auto it = g_rjRows.find(join + 1); it != g_rjRows.end() && it->first == k + 1 && it->second.act >= 0; ++it) { k = it->first; last = &it->second; }
    if (endT) *endT = k;
    if (endX) *endX = last ? last->x : 0.0;
    return last && (last->x >= goalX || (callEndT > 0 && k >= callEndT));
}

template <class FromOld, class SameKey>
inline int rejoinLayer(const std::vector<State>& v, long long t, FromOld fromOld, SameKey sameKey) {
    if (!g_rjOn || t <= g_rjAfter || t > g_rjAfter + kRjWindow) return -1;
    const auto it = g_rjRows.find(t);
    if (it == g_rjRows.end()) return -1;
    int exactIdx = -1;
    const RefRow& r = it->second;
    ++g_rjLayers;
    int walks[3] = {0, 0, 0};
    bool hit[3] = {false, false, false};
    for (size_t si = 0; si < v.size(); ++si) {
        const State& s = v[si];
        if (r.mode >= 0 && (int)s.mode != r.mode) continue;
        if (r.flip >= 0 && (int)s.flip != r.flip) continue;
        if (r.frame >= 0 && (int)s.frame != r.frame) continue;
        double wy = (double)s.y, wvy = (double)s.vy;
        if (r.frame < 0) refWorldOf(s, wy, wvy);
        const double dy = std::fabs(wy - r.y), dv = std::fabs(wvy - r.vy);
        const bool in[3] = {dy <= g_refEps && dv <= g_refEps && sameKey(s, r),
                            dy <= 2.0 && dv <= 0.5, dy <= 8.0 && dv <= 2.0};
        int k = 0;
        while (k < 3 && !in[k]) ++k;
        if (k == 3 || hit[k] || walks[k] >= kRjWalks) continue;
        ++walks[k];
        if (fromOld(s)) continue;
        for (int j = k; j < 3; ++j) hit[j] = true;
        if (hit[0]) { exactIdx = (int)si; break; }
    }
    for (int k = 0; k < 3; ++k)
        if (hit[k]) {
            ++g_rjLayersNear[k];
            if (g_rjFirst[k] < 0) { g_rjFirst[k] = t; g_rjMode[k] = r.mode; }
        }
    return exactIdx;
}

inline int refFind(const std::vector<State>& v, const RefRow& r) {
    for (size_t i = 0; i < v.size(); ++i)
        if (refMatches(v[i], r)) return (int)i;
    return -1;
}

inline bool refSameState(const State& a, const State& b) {
    State x = a, y = b;
    x.parent = y.parent = 0;
    x.action = y.action = 0;
    return std::memcmp(&x, &y, sizeof(State)) == 0;
}

inline int refFindExact(const std::vector<State>& v, const State& s) {
    for (size_t i = 0; i < v.size(); ++i)
        if (refSameState(v[i], s)) return (int)i;
    return -1;
}

template <class KeyFn>
inline int refNearestInCell(const std::vector<State>& v, uint64_t key,
                            const State& want, KeyFn keyFn) {
    int best = -1;
    double bd = 1e18;
    for (size_t i = 0; i < v.size(); ++i) {
        if (keyFn(v[i]) != key) continue;
        const double d = std::fabs((double)v[i].y - (double)want.y)
                       + std::fabs((double)v[i].vy - (double)want.vy);
        if (d < bd) { bd = d; best = (int)i; }
    }
    return best;
}

}
