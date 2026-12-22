#pragma once
#include "dp/e9census.hpp"

#include "dp/tickrate.hpp"
#include "dp/shared_const.hpp"
#include "dp/guard_hit.hpp"
#include <functional>
#include <memory>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace dp {

inline bool g_fed3640 = false;
namespace gdtrig {

inline std::string g_randLogFile;

inline bool g_areaCentreCover = false;

inline bool g_touchOwnOff = false;
inline bool g_touchCallLog = false;
inline std::atomic<long long> g_pcSpawnShadowFiredT{-1};
inline std::atomic<long long> g_pcSpawnShadowFiredN{0};
inline std::atomic<long long> g_touchOwnOffSkipped{0};

inline bool g_shadowParticle = false;

inline bool g_noopEditCover = false;

inline bool g_collEvent = false;
inline bool g_randLogReplay = false;
inline std::atomic<long long> g_vertWaitsY{0};

inline float eased(float x, int kind, float rate) {
    if (kind == 0) return x;
    const float r = rate > 0.0f ? rate : 2.0f;
    const float pi = 3.1415927f;
    auto bounce = [](float t) -> float {
        if (t < 0.36363637f) return t * 7.5625f * t;
        if (t < 0.72727275f) return (t - 0.54545456f) * 7.5625f * (t - 0.54545456f) + 0.75f;
        if (t < 0.90909094f) return (t - 0.8181818f) * 7.5625f * (t - 0.8181818f) + 0.9375f;
        return (t - 0.95454544f) * 7.5625f * (t - 0.95454544f) + 0.984375f;
    };
    switch (kind) {
    case 1: { const float y = x + x; return y >= 1.0f ? 1.0f - std::pow(2.0f - y, r) * 0.5f : std::pow(y, r) * 0.5f; }
    case 2: return std::pow(x, r);
    case 3: return std::pow(x, 1.0f / r);
    case 4: {
        if (x == 0.0f || x == 1.0f) return x;
        const float y = (x + x) - 1.0f;
        const float s = std::sin(((y - r * 0.25f) * pi * 2.0f) / r);
        return y < 0.0f ? std::pow(2.0f, y * 10.0f) * -0.5f * s : std::pow(2.0f, y * -10.0f) * s * 0.5f + 1.0f;
    }
    case 5: {
        if (x == 0.0f || x == 1.0f) return x;
        const float s = std::sin((((x - 1.0f) - r * 0.25f) * pi * 2.0f) / r);
        return s * -std::pow(2.0f, (x - 1.0f) * 10.0f);
    }
    case 6: {
        if (x == 0.0f || x == 1.0f) return x;
        const float s = std::sin(((x - r * 0.25f) * pi * 2.0f) / r);
        return s * std::pow(2.0f, x * -10.0f) + 1.0f;
    }
    case 7: return x >= 0.5f ? bounce((x + x) - 1.0f) * 0.5f + 0.5f : (1.0f - bounce(1.0f - (x + x))) * 0.5f;
    case 8: return 1.0f - bounce(1.0f - x);
    case 9: return bounce(x);
    case 10: { const float y = (x + x) - 1.0f; return (x + x) >= 1.0f ? (2.0f - std::pow(2.0f, y * -10.0f)) * 0.5f : std::pow(2.0f, y * 10.0f) * 0.5f; }
    case 11: return x == 0.0f ? 0.0f : std::pow(2.0f, (x - 1.0f) * 10.0f) - 0.001f;
    case 12: return x == 1.0f ? 1.0f : 1.0f - std::pow(2.0f, x * -10.0f);
    case 13: return (std::cos(x * pi) - 1.0f) * -0.5f;
    case 14: return 1.0f - std::cos(x * 1.5707964f);
    case 15: return std::sin(x * 1.5707964f);
    case 16: { const float y = x + x; if (y >= 1.0f) { const float z = y - 2.0f; return (z * 3.5949094f + 2.5949094f) * z * z * 0.5f + 1.0f; } return y * y * (y * 3.5949094f - 2.5949094f) * 0.5f; }
    case 17: return x * x * (x * 2.70158f - 1.70158f);
    case 18: { const float y = x - 1.0f; return (y * 2.70158f + 1.70158f) * y * y + 1.0f; }
    default: return x;
    }
}

struct KfEntry {
    double dur = 0, curveLen = 0, refRun = 0;
    int ease = 0; float rate = 0.0f;
    bool refOnly = false, curve = false, proximity = false;
    float pdx = 0.0f, pdy = 0.0f;
    double sclX = 0, sclY = 0, rot = 0; int spawnGroup = 0; float spawnDelay = 0.0f;
};
struct KfSpline {
    std::vector<double> X, Y, b, c, d; double b0 = 0.0;
    void build(const std::vector<double>& x, const std::vector<double>& y) {
        X = x; Y = y; const int n = (int)x.size();
        b.assign(n, 0.0); c.assign(n, 0.0); d.assign(n, 0.0);
        if (n < 3) return;
        std::vector<double> h(n - 1);
        for (int i = 0; i < n - 1; ++i) h[i] = x[i + 1] - x[i];
        std::vector<double> lo(n, 0.0), di(n, 0.0), up(n, 0.0), r(n, 0.0);
        di[0] = 2.0; di[n - 1] = 2.0;
        for (int i = 1; i < n - 1; ++i) {
            lo[i] = h[i - 1] / 3.0; di[i] = 2.0 * (h[i - 1] + h[i]) / 3.0; up[i] = h[i] / 3.0;
            r[i] = (y[i + 1] - y[i]) / h[i] - (y[i] - y[i - 1]) / h[i - 1];
        }
        for (int i = 1; i < n; ++i) { const double w = lo[i] / di[i - 1]; di[i] -= w * up[i - 1]; r[i] -= w * r[i - 1]; }
        c[n - 1] = r[n - 1] / di[n - 1];
        for (int i = n - 2; i >= 0; --i) c[i] = (r[i] - up[i] * c[i + 1]) / di[i];
        for (int i = 0; i < n - 1; ++i) {
            d[i] = (c[i + 1] - c[i]) / (3.0 * h[i]);
            b[i] = (y[i + 1] - y[i]) / h[i] - (2.0 * c[i] + c[i + 1]) * h[i] / 3.0;
        }
        const double hh = h[n - 2];
        b[n - 1] = 3.0 * d[n - 2] * hh * hh + 2.0 * c[n - 2] * hh + b[n - 2];
        d[n - 1] = 0.0; b0 = b[0];
    }
    double at(double x) const {
        const int n = (int)X.size();
        if (n < 3) return 0.0;
        if (x < X[0]) { const double h = x - X[0]; return (0.0 * h + b0) * h + Y[0]; }
        if (x > X[n - 1]) { const double h = x - X[n - 1]; return (c[n - 1] * h + b[n - 1]) * h + Y[n - 1]; }
        const int i = (int)(std::upper_bound(X.begin(), X.end(), x) - X.begin()) - 1;
        const int k = std::max(0, std::min(n - 1, i));
        const double h = x - X[k];
        return ((d[k] * h + c[k]) * h + b[k]) * h + Y[k];
    }
};
struct KfTrig {
    std::vector<KfEntry> e; std::vector<KfSpline> sx, sy; double cmdDur = 0.0; bool ok = false;
    void finish() {
        const int n = (int)e.size();
        sx.assign(n, KfSpline()); sy.assign(n, KfSpline());
        cmdDur = 0.0; for (int i = 0; i + 1 < n; ++i) cmdDur += e[i].dur;
        ok = n >= 2;
        for (int i = 0; i < n; ++i) {
            if (e[i].sclX != 0.0 && i > 0) ok = false;
            if (i > 0 && (e[i].sclY != 0.0 || e[i].rot != 0.0)) ok = false;
            if (e[i].spawnGroup > 0 && i >= 64) ok = false;
            if (!(e[i].curveLen > 0.0)) continue;
            std::vector<double> T{0.0}, PX{0.0}, PY{0.0};
            double acc = 0.0; int k = i;
            while (k + 1 < n && acc + 1e-6 < e[i].curveLen) { acc += std::max(e[k].dur, 1e-5); ++k; T.push_back(acc); PX.push_back(PX.back() + (double)e[k].pdx); PY.push_back(PY.back() + (double)e[k].pdy); }
            if (T.size() < 3) continue;
            sx[i].build(T, PX); sy[i].build(T, PY);
        }
    }

    void eval(double tNow, double& ox, double& oy, uint64_t* spawned = nullptr, std::vector<std::pair<int, double>>* fired = nullptr) const {
        ox = oy = 0.0;
        const int n = (int)e.size(); if (n < 2) return;
        double t = tNow, cum = 0.0; int ci = 0; const KfEntry* cur = nullptr;
        for (int i = 0; i < n - 1; ++i) {
            cur = &e[i];
            if (cur->refRun > 0.0 && t < cur->refRun) t = cur->refRun * (double)eased((float)(t / cur->refRun), cur->ease, cur->rate);
            if (t < cur->dur || ci == n - 2) { cum += t; break; }
            t -= cur->dur; cum += cur->dur; ++ci;
        }
        double u = cum; bool curved = false;
        for (int i = 0; i < n - 1; ++i) {
            const KfEntry& A = e[i]; const KfEntry& B = e[i + 1];
            bool prox11 = false;
            if (A.curveLen > 0.0 && u < A.curveLen) {
                double s = u;
                if (cur && t < cur->dur && cur->ease > 0 && !cur->refOnly && cur->refRun <= 0.0) {
                    const double f = (double)eased((float)(t / cur->dur), cur->ease, cur->rate);
                    s = (u - t) + cur->dur * f;
                    if (cur->proximity && 0.95 < f) prox11 = true;
                }
                curved = true;
                ox += sx[i].at(s); oy += sy[i].at(s);
            }
            const bool last = (i == n - 2) && (cmdDur > tNow);
            double frac; bool fire = false;
            if (u < A.dur || last) {
                frac = u / A.dur;
                if (A.ease > 0 && !A.refOnly && A.refRun <= 0.0) frac = (double)eased((float)frac, A.ease, A.rate);
                fire = (A.proximity && 0.95 < frac) || prox11;
            } else { frac = 1.0; fire = true; }
            if (fire && A.spawnGroup > 0 && spawned && fired && i < 64 && !((*spawned >> i) & 1ull)) { *spawned |= 1ull << i; fired->push_back(std::make_pair(A.spawnGroup, (double)A.spawnDelay)); }
            if (!curved) { ox += (double)B.pdx * frac; oy += (double)B.pdy * frac; }
            if (u < A.dur) break;
            u -= A.dur;
        }
    }
};
inline std::map<int, std::vector<KfTrig>> g_kfTable;
inline bool g_kfOn = false;
inline bool kfRuns(int uid) {
    const auto it = g_kfTable.find(uid);
    if (!g_kfOn) return false;
    if (it == g_kfTable.end()) return false;
    if (it->second.empty()) return false;
    for (const KfTrig& k : it->second) if (!k.ok) return false;
    return true;
}

inline bool g_ordKeyedX = false;

inline bool g_chanDirPlain = true;

inline bool g_shadowRgOrd = false;

inline bool g_tpRespawn = true;

inline bool g_tpResetSkip = true;

inline bool g_tpLate = false;
struct TrigDef {
    int uid = 0, id = 0, target = 0, center = 0, chan = 0, touch = 0, spawn = 0, togon = -1, ease = 0, t360 = 0;
    int actgrpCol = -1;
    bool spawnOnly = false;
    double cx = 0, cy = 0, dur = 0, ox = 0, oy = 0, erate = 2.0, deg = 0;
    bool lockPlayer = false, lockCam = false;
    bool lockCX = false, lockCY = false;
    bool camLockOk = false;
    bool lockPX = false, lockPY = false;
    double modX = 1.0, modY = 1.0;
    bool lockrot = false;
    bool followOk = false; double fMx = 0.0, fMy = 0.0;
    double tw = 0;
    bool areaStopOk = false;
    bool areaOk = false;
    bool editOk = false;
    double sdelay = 0;
    float srange = 0.f;
    bool srangeUnknown = false;
    bool sord = false, remap = false, silent = false;

    bool tmOk = false; int tmItem = 0; double tmStart = 0, tmStop = 0; bool tmStopOn = false, tmDontOverride = false, tmIgnoreTW = false, tmStartPaused = false; float tmMod = 1.0f;
    bool sordd = false;

    bool itemCmp = false; int i1mode = 0, i2mode = 0, item1 = 0, item2 = 0, res1 = 0, res2 = 0, res3 = 0, rnd1 = 0, rnd2 = 0, sgn1 = 0, sgn2 = 0; float mod1 = 0, mod2 = 0, tol = 0;

    bool edOk = false, pkOk = false, psOk = false; int edTmode = 1, pkItem = 0, pkCount = 0, pkMode = 0; bool pkOverride = false; float pkFactor = 0; bool psEnable = false, psAll = false, psReset = false;
    int mvaObj = 0; bool mvaCol = false;
    bool tpPlayer = false, tpCol = false;
    int ctrObj = 0; bool ctrCol = false;
    double dirDist = 0.0;
    bool mvtgt = false, dynmode = false; int mvaxis = 0, tmodctr = 0;
    std::vector<std::pair<int, int>> remapTo;
    int resetRemap = -1;
    std::string raw;
    double gmod = 1.0; int gpl = 0;

    bool pcOk = false;
    int optp1 = 0, optp2 = 0, optudg = 0;
    int stopMode = 0;
    bool stopCtrl = false;
    bool multi = true;
    int ord = 0;

    int collA = 0, collB = 0; bool collActivate = false, collOk = false;
    bool collPlayer = false, collOnExit = false;
    bool remapOk = false;

    bool seqOk = false, seqUnique = false; std::vector<std::pair<int, int>> seqTargets; int seqMode = 0, seqResetMode = 0; double seqMinInt = 0, seqReset = 0;

    bool randOk = false; double randChance = 0.0;
    bool randFixed = false;

    bool cntOk = false, cntAct = false, cntMulti = false; int cntItem = 0, cntCount = 0, cntMode = 0;
    bool sclOk = false; double sclX = 1.0, sclY = 1.0;
    bool sclRel = false;

    bool evOk = false; std::vector<int> evList; int evKey = 0;
    int rgSwarm = 0, rgSwch = -1, rgDir = 0, rgSortDir = 0; bool rgChanOnly = false;
};

struct AreaDef {
    int uid = 0, target = 0, special = -1, center = 0, dirType = 1, eInType = 0, eInBuf = -1;
    int index = 0;
    bool inbound = false, twoDir = false;
    double len = 0, off = 0, modFront = 1, modBack = 1, deadzone = 0, moveX = 0, moveY = 0, eInRate = 2;
    bool angleMode = false;
    double moveDist = 0;

    bool eOutOn = false;
    int eOutType = 0, eOutBuf = -1;
    double eOutRate = 2;

    bool scaleKind = false; double scaleX = 0, scaleY = 0;

    double offY = 0, relFade = 0; bool relative = false;
    double angle = 0;

    double lenV = 0, offV = 0, offYV = 0, moveXV = 0, moveYV = 0, moveDistV = 0, angleV = 0;
    bool anyVar() const { return lenV != 0 || offV != 0 || offYV != 0 || moveXV != 0 || moveYV != 0 || moveDistV != 0 || angleV != 0; }
};

struct AreaEdit {
    int uid = 0, target = 0, type = 0, buf = -1;
    bool useEffect = false;
    float dur = 0, rate = 2;
    std::vector<std::pair<int, float>> fields;
};

struct Cam {
    double l = 0, b = 0, w = 0, h = 0;
    bool ok = false;
    bool okY = false;
};

struct ObjState {
    int uid = 0;
    double x = 0, y = 0, rot = 0;
    int counter = 0;
    bool areaXLock = false, areaKidSkip = false, areaAlways = false;
    bool noOwnRot = false;
    int secX = 0;
    long long areaStamp = 0;
    float asx = 1.0f, asy = 1.0f;
    float osx = 1.0f, osy = 1.0f;
    float ax = 0, ay = 0;
    int lastTrig = -1, lastTrigId = 0;
    long long rank = -1;
    bool blindArea = false;
    bool blind = false;
    bool on() const { return counter >= 0; }
    IntSpan groups;
};

inline bool g_collectSclMoved = false;
struct OrderedSpawnMember { int uid; float x; };

class TrigShadow {
public:
    CowPages<ObjState> objs;
    std::shared_ptr<std::deque<std::vector<int>>> groupStore_ = std::make_shared<std::deque<std::vector<int>>>();
    SharedConst<std::unordered_map<int, size_t>> byUid;
    SharedConst<std::unordered_map<int, std::vector<size_t>>> members;
    std::unordered_map<int, bool> groupBit;
    SharedConst<std::set<int>> covered;
    long long fired = 0, queueWaits = 0;

    bool controlsDisabled[2] = {false, false};
    struct Event { long long step; int uid, id; std::string raw; bool late = false; };
    SharedLog<std::pair<long long, int>> spawnReach;

    std::vector<std::pair<long long, int>> watchReach;
    SharedConst<std::unordered_map<int, bool>> watch_;
    std::set<int> watchOnce_;
    void watchSpawn(int uid, bool multi) { watch_.mut()[uid] = multi; }

    SharedConst<std::unordered_map<size_t, std::pair<double, double>>> boxOff_;
    void setBoxOffset(int uid, double dx, double dy) {
        if (dx == 0.0 && dy == 0.0) return;
        const auto it = byUid.find(uid);
        if (it != byUid.end()) boxOff_.mut()[it->second] = {dx, dy};
    }
    std::pair<double, double> boxOffsetOf(size_t i) const {
        if (boxOff_->empty()) return {0.0, 0.0};
        const auto it = boxOff_->find(i);
        return it == boxOff_->end() ? std::pair<double, double>{0.0, 0.0} : it->second;
    }
    SharedLog<std::pair<long long, int>> spawnFires;
    long long timerSpawns = 0;
    size_t timersHeld() const { return timers_.size(); }
    double timerTimeForTest(int item) const { const auto it = timers_.find(item); return it == timers_.end() ? -1.0 : it->second.time; }
    std::vector<Event> events;
    struct GravChange { long long step; int player; double value; int uid; bool late = false; };
    std::vector<GravChange> gravChanges;
    struct CtrlChange { long long step; int player; bool disabled; };
    std::vector<CtrlChange> ctrlChanges;
    bool playerHidden = false;
    std::vector<std::pair<long long, bool>> hiddenChanges;

    void copyCensus(long long* v) const {
        v[0] = (long long)(events.size() + gravChanges.size() + ctrlChanges.size() + hiddenChanges.size());
        v[1] = (long long)(spawnFires.size() + spawnReach.size());
        v[2] = (long long)(evAt_.size() + gtogAt_.size() + touchAt_.size() + itemAt_.size() + spawnAt_.size());
        v[3] = (long long)(pending_.size() + cmds_.size() + evListen_.size());
        v[4] = (long long)(areaDefs_.size() + areaEdits_.size() + areaTrans_.size() + areaEO_.size() + seq_.size() + itemCount_.size() + countReg_.size() + groupBit.size());
    }

    void addObject(int uid, double x, double y, double rot, int counter, const std::vector<int>& groups, long long rank = -1) {
        ObjState o;
        o.secX = std::max(0, (int)((float)x * 0.01f));
        o.uid = uid; o.x = x; o.y = y; o.rot = rot; o.counter = counter; o.rank = rank;
        if (!groups.empty()) { groupStore_->push_back(groups); o.groups = IntSpan(groupStore_->back()); }
        byUid.mut()[uid] = objs.size();
        for (int g : groups) members.mut()[g].push_back(objs.size());
        objs.push_back(o);
    }
    void setGroupBit(int g, bool on) { groupBit[g] = on; }
    void setOrderedSpawnMembers(int g, std::vector<OrderedSpawnMember> list) { orderedSpawnMembers_.mut()[g] = std::move(list); }

    void setItemForTest(int item, int n) { updateCountForItem(item, n); }
    void setPersistForTest(int item, bool on) { if (on) persistItems_.insert(item); else persistItems_.erase(item); }

    void setObjectType(int uid, int type) {
        const auto it = byUid.find(uid);
        if (it != byUid.end()) objs.mut(it->second).noOwnRot = (type == 0 || type == 21 || type == 25);
    }

    void markRandom(int uid, double chance, bool fixedOnly = false) {
        const bool fixed = (float)chance >= 100.0f || (float)chance < 0.0f;
        if (fixedOnly && !fixed) return;
        for (TrigDef& t : trigs_.mut()) if (t.uid == uid && t.id == 1912) { t.randOk = true; t.randChance = chance; t.randFixed = fixedOnly; }
    }
    void enableSpawnDelayRng() {
        spawnDelayRng_ = true;
        for (TrigDef& t : trigs_.mut()) if (t.id == 1268 && t.srange != 0.f) t.randOk = true;
    }
    void disableTriggerRng() {
        spawnDelayRng_ = drawOnFollow = rngPinFirst_ = false;
        for (TrigDef& t : trigs_.mut()) if (isTriggerRngDraw(t)) {
            t.randOk = false;
            modelled_.erase(t.uid);
        }
    }
    void addTrigger(const TrigDef& t) { trigs_.push_back(t); if (!t.remapTo.empty()) anyRemap_ = true; }

    void setTimer(int uid, int item, double start, double stop, bool stopOn, bool dontOverride, bool ignoreTW, bool startPaused, float mod) {
        for (TrigDef& t : trigs_.mut()) if (t.id == 3614 && t.uid == uid) {
            t.tmOk = true; t.tmItem = item; t.tmStart = start; t.tmStop = stop; t.tmStopOn = stopOn; t.tmDontOverride = dontOverride; t.tmIgnoreTW = ignoreTW; t.tmStartPaused = startPaused; t.tmMod = mod;
        }
    }
    void setToggleBoxes(const std::map<int, int>& boxes) {
        for (TrigDef& t : trigs_.mut()) if (t.id == 1594 && t.touch) {
            const auto it = boxes.find(t.uid);
            if (it == boxes.end()) continue;
            if (it->second == 2) { if (t.spawnOnly) t.togon = 1; else if (t.actgrpCol >= 0) t.togon = t.actgrpCol; }
            else t.togon = it->second;
        }
    }

    static bool runs(const TrigDef& t) { return runsOld(t); }
    static bool runsOld(const TrigDef& t) {
        const bool plainMove = t.id == 901 && !t.touch && !t.spawn && !t.lockPlayer && (!t.lockCam || t.camLockOk) && t.center == 0 && t.chan == 0;
        const bool plainToggle = t.id == 1049 && !t.touch && !t.spawn && t.chan == 0;
        const bool timewarp = (t.id == 1935 || t.id == 1612 || t.id == 1613) && !t.touch && !t.spawn;
        const bool rotate = t.id == 1346 && !t.touch && !t.spawn && !t.lockCam && !t.lockPlayer && t.chan == 0;
        const bool areaMove = (t.id == 3006 || t.id == 3008) && t.areaOk && !t.touch && !t.spawn && t.chan == 0;
        return plainMove || plainToggle || rotate || timewarp || areaMove;
    }

    static bool kindRuns(const TrigDef& t, bool touchFed = false, bool recordComplete = false, bool chanModel = false, bool evFed = false) {

        if ((t.touch && (!touchFed || (!recordComplete && (t.id == 1268 || t.id == 1616)))) || (t.chan != 0 && !t.spawn && !chanModel)) return false;
        switch (t.id) {
            case 901: return (!t.lockCam || t.camLockOk) && t.dirDist == 0.0 && (t.center == 0 || (t.mvtgt && !t.dynmode));
            case 1049: return true;
            case 3033: return kfRuns(t.uid);
            case 1347: return t.followOk;
            case 3640: return dp::g_fed3640;
            case 1594: return t.touch && t.togon >= 0;
            case 1346: return !t.lockCam && !t.lockPlayer;
            case 1935: case 1612: case 1613: case 2899: case 2900: case 2066: case 3022: case 1616: return true;
            case 3006: case 3008: return t.areaOk;
            case 3011: case 3012: case 3013: case 3014: case 3015: return t.editOk;
            case 3024: return t.areaStopOk;
            case 1815: return t.collOk;
            case 3620: return t.itemCmp;
            case 1268: return spawnDelayKnown(t) && (!t.remap || t.remapOk) && !t.sord && !t.silent;
            case 3614: return t.tmOk;
            case 3607: return t.seqOk;
            case 3604: return evFed && t.evOk;
            case 1932: return t.pcOk;
            case 1912: case 2068: return t.randOk;
            case 2067: return t.sclOk;
            case 1611: case 1811: return t.cntOk;
            case 3619: return t.edOk;
            case 1817: return t.pkOk;
            case 3641: return t.psOk;
        }
        return false;
    }

    bool modelled(int uid) const { return modelled_.count(uid) > 0; }

    bool isPcSpawn(int uid) const { const auto it = trigByUid_.find(uid); return it != trigByUid_.end() && trigs_[it->second].id == 1932 && trigs_[it->second].pcOk; }

    bool kindRunsNow(const TrigDef& t) const { return kindRuns(t, touchFed_, recordComplete_, chanModel_, evFed_); }
    bool touchWasFed() const { return touchFed_; }
    bool chanModelOn() const { return chanModel_; }
    bool modelledT(const TrigDef& t) const { return modelled_.count(t.uid) > 0; }

    void setTouchEvents(const std::map<long long, std::vector<int>>& byStep) { touchAt_ = byStep; touchFed_ = true; }

    void addItemEvent(long long step, int item, int delta) { itemAt_[step].push_back({item, delta}); }
    long long itemsFed = 0;
    int itemCountOf(int item) const { const auto it = itemCount_.find(item < 0 ? 0 : (item > 9999 ? 9999 : item)); return it == itemCount_.end() ? 0 : it->second; }
    void addTouchEvent(long long step, int uid, bool late = false) { touchAt_[step].push_back(uid); touchFed_ = true; if (late) lateAt_.insert({step, uid}); }

    void fireTouchLate(int uid, bool button = false) {
        if (!touchFed_) return;
        const auto ti = trigByUid_.find(uid);
        if (ti == trigByUid_.end()) return;
        const TrigDef x = trigs_[ti->second];
        if (!x.touch || !modelled_.count(x.uid)) return;
        if (g_touchCallLog) { const auto bl = byUid.find(x.uid); std::printf("touchcall: step=%lld uid=%d own_on=%d skipped=%d late=1\n", curTick_, x.uid, (bl != byUid.end() && objs[bl->second].on()) ? 1 : 0, (g_touchOwnOff && bl != byUid.end() && !objs[bl->second].on()) ? 1 : 0); }
        if (g_touchOwnOff) { const auto bo = byUid.find(x.uid); if (bo != byUid.end() && !objs[bo->second].on()) { g_touchOwnOffSkipped.fetch_add(1, std::memory_order_relaxed); return; } }
        const size_t had = pendLen_;
        curLate_ = button;
        touchCall_ = true;
        fire(x);
        touchCall_ = false;
        curLate_ = false;
        if (button) return;

        if (spawnPhase == 2 && pendLen_ > had) updateSpawns(had);
    }

    void setEventsFed() { evFed_ = true; }
    bool eventsFed() const { return evFed_; }
    void addGameEvent(long long step, int ev, int material = 0, int player = 0) { evAt_[step].push_back({ev, material, player}); }

    void raiseEvent(int ev, int material = 0, int player = 0) {
        if (!evFed_) return;
        const int key = material * 10000 + player;
        if (evDone_.insert({ev, key}).second) {
            const size_t n = evListen_.size();
            for (size_t i = 0; i < n; ++i) {
                if (evListen_[i].ev != ev || evListen_[i].key != key) continue;
                const EvListener L = evListen_[i];
                const int keepSp = curSpawnUid_; const SpawnRemap keepR = curRemap_;
                curSpawnUid_ = L.trigUid; curRemap_ = L.remap;
                spawnGroup(L.target, false, 0.0);
                curRemap_ = keepR; curSpawnUid_ = keepSp;
                ++eventsRaised;
            }
        }
        if (player != 0) raiseEvent(ev, material, 0);
    }

    bool lateRaise_ = false;
    void raiseEventLate(int ev, int material = 0, int player = 0) {
        const size_t had = pendLen_;
        lateRaise_ = true;
        raiseEvent(ev, material, player);
        lateRaise_ = false;
        if (spawnPhase == 2 && pendLen_ > had) updateSpawns(had);
    }
    void endEventStep() { evDone_.clear(); }
    long long eventsRaised = 0;

    void addPlayerContact(long long step, int blockId, bool enter) { collAt_[step].push_back({blockId, enter}); }
    void playerContactLate(int blockId, bool enter) {
        const size_t had = pendLen_;
        playerContact(blockId, enter);
        if (spawnPhase == 2 && pendLen_ > had) updateSpawns(had);
    }
    long long contactCalls = 0;
    void setMultiMap(const std::unordered_map<int, bool>& m) { multiMap_ = m; }
    void setAreaEffectIds(const std::unordered_map<int, int>& m) { areaFx_ = m; }

    void addAreaEditInfo(int uid, int target, bool useEffect) { areaEditInfo_.mut()[uid] = {target, useEffect}; }
    const std::pair<int, bool>* editInfoOf(const TrigDef& t) const { if (t.id < 3011 || t.id > 3015) return nullptr; const auto it = areaEditInfo_.find(t.uid); return it == areaEditInfo_.end() ? nullptr : &it->second; }
    void setAttempt(int a) { attemptNo_ = a; }
    void setCrossRef(const std::map<long long, double>& m) { crossRef_ = m; }
    bool recordComplete() const { return recordComplete_; }
    void setRecordComplete(bool c) { recordComplete_ = c; }

    void setSpawnEvents(const std::map<long long, std::vector<int>>& byStep, int mode) { spawnAt_ = byStep; spawnFedOn_ = mode > 0; spawnFedStops_ = true; spawnFedMode_ = mode; }

    void addGroupToggleEvent(long long step, int group, bool on, int uid = 0) { gtogAt_[step].push_back({group, on, uid}); gtogFed_ = true; }

    void setGroupToggleFed(const std::set<int>& taps = {}) { gtogFed_ = true; gtogTaps_ = taps; }
    bool groupTogglesFed() const { return gtogFed_; }

    void toggleGroupLate(int group, bool on, int uid) {
        if (!gtogFed_) return;
        SpawnPhaseScope phase(spawnDedupePhase_, SpawnPhase::NextHead);
        toggleGroupTriggered(group, on, uid);
        ++groupToggleFed;
    }
    void addArea(const AreaDef& a) { areaDefs_[a.uid] = a; areaOrig_.mut()[a.uid] = a; }
    void addAreaEdit(const AreaEdit& e) { areaEdits_[e.uid] = e; }

    void addUncoveredArea(int uid, int index) { uncoveredAreas_.mut().push_back({uid, index}); }

    void setAreaFlag(int uid, char which) {
        const auto bi = byUid.find(uid);
        if (bi == byUid.end()) return;
        if (which == 'X') objs.mut(bi->second).areaXLock = true;
        else if (which == 'K') objs.mut(bi->second).areaKidSkip = true;
        else if (which == 'P') objs.mut(bi->second).areaAlways = true;
    }
    void addAreaArray(int i, std::vector<int> uids) { areaArrays_.mut()[i] = std::move(uids); }
    void addAreaDict(int i, std::unordered_map<int, std::vector<int>> d) { areaDicts_.mut()[i] = std::move(d); }
    bool areaTablesFor(int index) const { return index < 1 || (areaArrays_.count(index - 1) && areaArrays_.count(index) && areaDicts_.count(index + 1)); }
    static bool ignorableTrigger(int id) { return ignorable(id); }

    bool settingsInert = false;
    bool ign(int id) const { return ignorable(id) || (settingsInert && id == 3662); }

    std::unordered_set<int> noopUids_;
    void addNoopTrigger(int uid) { noopUids_.insert(uid); }
    long long contactUncovered = 0;
    std::vector<std::pair<int, int>> noopIndex_;
    void noteNoopIndex(int uid, int index) { noopIndex_.push_back({uid, index}); }
    void takeEditedNoops() {
        long long n = 0;
        for (const auto& na : noopIndex_) {
            const auto bi = byUid.find(na.first);
            if (!noopUids_.count(na.first) || bi == byUid.end()) continue;
            bool hit = false;
            for (const TrigDef& t : trigs_) {
                if (t.id < 3011 || t.id > 3015) continue;
                const auto* ei = editInfoOf(t);
                if (ei && ei->second) { const auto fx = areaFx_.find(na.first); hit = hit || (fx != areaFx_.end() && (fx->second == ei->first || ei->first <= 0)); }
                else for (int g : objs[bi->second].groups) hit = hit || g == t.target;
            }
            if (!hit) continue;
            noopUids_.erase(na.first); addUncoveredArea(na.first, na.second); ++n;
        }
        std::printf("trigshadow: --noopeditcover: %lld Area(s) without a displacement that an Edit Area can reach, taken as not run\n", n);
    }
    bool ignT(const TrigDef& t) const { return ign(t.id) || (!noopUids_.empty() && noopUids_.count(t.uid) > 0); }

    static bool namesGroup(const TrigDef& y, int g) { for (const auto& e : y.seqTargets) if (e.first == g) return true; return false; }

    static bool activates(const TrigDef& y, int g) { return g == y.target || ((y.id == 3620 || y.id == 3609 || y.id == 1912) && g == y.center) || ((y.id == 3607 || y.id == 2068) && namesGroup(y, g)); }
    static bool isActivator(int id) { static const std::set<int> k = {3620, 1268, 1611, 1811, 1815, 1817, 1912, 2068, 3604, 3607, 3608, 3609, 3614, 3615, 1595, 1594, 1598, 1614, 3640, 3643}; return k.count(id) > 0 && !(g_shadowParticle && id == 3608); }

    void finish() {
        if (!multiMap_.empty()) for (TrigDef& x : trigs_) { const auto mi = multiMap_.find(x.uid); if (mi != multiMap_.end()) x.multi = mi->second; }
        for (auto& kv : members)
            std::stable_sort(kv.second.begin(), kv.second.end(), [&](size_t a, size_t b) { return objs[a].rank < objs[b].rank; });
        if (g_noopEditCover) takeEditedNoops();

        for (size_t i = 0; i < trigs_.size(); ++i) trigByUid_.mut()[trigs_[i].uid] = i;
        if (spawnModel) {
            for (const TrigDef& t : trigs_) if (kindRuns(t, touchFed_, recordComplete_, chanModel_, evFed_)) modelled_.insert(t.uid);
        } else {
            for (const TrigDef& t : trigs_) if (kindRuns(t) && !t.spawn && t.id != 1268) modelled_.insert(t.uid);
        }
        if (gtogFed_) for (const TrigDef& t : trigs_) if (t.id == 1595 && (gtogTaps_.empty() || gtogTaps_.count(t.uid))) modelled_.insert(t.uid);

        auto checkOrderedGroup = [&](const TrigDef& t, int g) {
            if (!t.sordd || !modelledT(t)) return;
            const auto m = members.find(g);
            if (m == members.end()) return;
            bool keyed = false, oneX = true, have = false; double x0 = 0.0;
            for (size_t i : m->second) {
                const auto ti = trigByUid_.find(objs[i].uid);
                if (ti == trigByUid_.end()) continue;
                const TrigDef& gt = trigs_[ti->second];
                if (gt.ord != 0 || gt.chan != 0) keyed = true;
                if (!have) { x0 = gt.cx; have = true; } else if (gt.cx != x0) oneX = false;
            }
            if (keyed && !oneX && !g_ordKeyedX) modelled_.erase(t.uid);
        };
        std::map<int, std::set<int>> remappedSpawners;
        for (const TrigDef& sp : trigs_) {
            if (sp.id != 1268) continue;
            checkOrderedGroup(sp, sp.target);
            if (sp.remapTo.empty()) continue;
            forSpawnRemap(sp, [&](const TrigDef& t, int g, bool centre) {
                if (centre || t.id != 1268 || !t.spawn) return;
                remappedSpawners[g].insert(t.uid);
                checkOrderedGroup(t, g);
            });
        }
        for (const TrigDef& t : trigs_)
            if (t.id == 1616 && modelled_.count(t.uid)) {
                bool bad = t.stopCtrl;
                if (!bad && t.stopMode != 0) {
                    const auto m = members.find(t.target);
                    if (m != members.end())
                        for (size_t i : m->second) {
                            const auto ti = trigByUid_.find(objs[i].uid);
                            if (ti != trigByUid_.end() && trigs_[ti->second].id >= 3006 && trigs_[ti->second].id <= 3010) { bad = true; break; }
                        }
                }
                if (bad) modelled_.erase(t.uid);
            }
        if (unknownActivators)
            for (const TrigDef& x : trigs_) if (x.spawn) modelled_.erase(x.uid);
        for (bool changed = true; changed;) {
            changed = false;
            for (const TrigDef& x : trigs_) {
                if (!x.spawn || !modelled_.count(x.uid)) continue;
                const auto bi = byUid.find(x.uid);
                bool ok = bi != byUid.end();
                if (!ok) continue;
                for (int g : objs[bi->second].groups) {
                    const auto it = remappedSpawners.find(g);
                    if (it == remappedSpawners.end()) continue;
                    for (int uid : it->second)
                        if (!modelled(uid)) { ok = false; spawnBlockers_.mut()[x.uid].insert(1268); break; }
                    if (!ok) break;
                }
                if (ok)
                    for (const TrigDef& y : trigs_) {
                        if (!isActivator(y.id) || modelled_.count(y.uid)) continue;
                        for (int g : objs[bi->second].groups) if (activates(y, g)) { ok = false; spawnBlockers_.mut()[x.uid].insert(y.id); break; }
                        if (!ok) break;
                    }
                if (!ok) { modelled_.erase(x.uid); changed = true; }
            }
            if (spawnDelayRng_) {

                bool missingDraw = spawnFedOn_ && spawnFedMode_ == 2;
                for (const TrigDef& t : trigs_)
                    if (isTriggerRngDraw(t) && !modelledT(t)) { missingDraw = true; break; }
                if (missingDraw) {
                    std::printf("random: a trigger RNG call is not covered; using no predicted RNG draws\n");
                    disableTriggerRng();
                    changed = true;
                }
            }
        }

        if (spawnDelayRng_) spawnPhase = 0;
        if (spawnFedOn_) {
            auto actName = [](const TrigDef& y) -> std::string {
                switch (y.id) {
                    case 1595: return "Touch"; case 1611: return "Count"; case 1815: return "Collision"; case 1912: return "Random"; case 2068: return "AdvRandom";
                    case 3607: case 3608: case 3609: return "AdvRandom/Sequence"; case 3604: return "Event"; case 1268: return y.remap ? "remap" : "Spawn(other)";
                    default: return "id" + std::to_string(y.id);
                }
            };
            for (const TrigDef& x : trigs_) {
                if (!x.spawn || modelled_.count(x.uid)) continue;
                std::set<std::string>& r = fedReason_.mut()[x.uid];
                if (unknownActivators) r.insert("unknown");
                const auto bi = byUid.find(x.uid);
                if (bi != byUid.end())
                    for (const TrigDef& y : trigs_) {
                        if (!isActivator(y.id) || modelled_.count(y.uid)) continue;
                        for (int g : objs[bi->second].groups) if (g == y.target || ((y.id == 3607 || y.id == 2068) && namesGroup(y, g))) { r.insert(actName(y)); break; }
                    }
                const auto blockers = spawnBlockers_.find(x.uid);
                if (blockers != spawnBlockers_.end() && blockers->second.count(1268) && r.empty()) r.insert("remap");
                if (r.empty()) r.insert("other");
            }
        }
        if (spawnFedOn_)
            for (const TrigDef& t : trigs_) {
                if (t.chan != 0 && !chanModel_) continue;
                if (t.id == 1268 && !spawnDelayKnown(t)) continue;
                if (t.spawn) {

                    if ((t.id == 1268 || (kindRuns(t, true, recordComplete_, chanModel_, evFed_) && (recordComplete_ || t.id != 1616))) && (spawnFedMode_ == 2 || !modelled_.count(t.uid) || (t.id == 901 && t.mvtgt))) { fedSpawn_.insert(t.uid); modelled_.insert(t.uid); }
                } else if (t.id == 1268 && !modelled_.count(t.uid)) modelled_.insert(t.uid);
            }
        if (!spawnFedOn_ && spawnFedStops_ && recordComplete_)
            for (const TrigDef& t : trigs_)
                if (t.id == 1616 && t.spawn && !modelled_.count(t.uid) && kindRuns(t, true, recordComplete_, chanModel_, evFed_) && !(t.chan != 0 && !chanModel_)) { fedSpawn_.insert(t.uid); modelled_.insert(t.uid); }

        {
            std::map<int, std::set<std::string>> R;
            std::vector<size_t> work;
            for (size_t i = 0; i < trigs_.size(); ++i) {
                const TrigDef& y = trigs_[i];
                if (!modelled_.count(y.uid)) continue;
                if (y.touch || (gtogFed_ && y.id == 1595)) R[y.uid].insert("touch");
                if (fedSpawn_.count(y.uid)) { const auto fr = fedReason_.find(y.uid); if (fr != fedReason_.end()) R[y.uid].insert(fr->second.begin(), fr->second.end()); else R[y.uid].insert("self-check"); }
                if (R.count(y.uid)) work.push_back(i);
            }
            while (!work.empty()) {
                const TrigDef y = trigs_[work.back()];
                work.pop_back();
                const std::set<std::string> ry = R[y.uid];
                for (const std::string& s : ry) { fedGroupReasons_.mut()[y.target].insert(s); if (y.center) fedGroupReasons_.mut()[y.center].insert(s); }
                touchFedGroups_.insert(y.target);
                if (y.center) touchFedGroups_.insert(y.center);
                if (y.id != 1268) continue;
                const auto m = members.find(y.target);
                if (m == members.end()) continue;
                for (size_t oi : m->second) {
                    const auto ti = trigByUid_.find(objs[oi].uid);
                    if (ti == trigByUid_.end() || !trigs_[ti->second].spawn || !modelled_.count(trigs_[ti->second].uid)) continue;
                    std::set<std::string>& rz = R[trigs_[ti->second].uid];
                    const size_t before = rz.size();
                    rz.insert(ry.begin(), ry.end());
                    if (rz.size() != before) work.push_back(ti->second);
                }
            }
        }
        for (const TrigDef& t : trigs_) if (!ign(t.id) && modelled_.count(t.uid) && (t.id == 901 || t.id == 1346 || t.id == 1347 || t.id == 1049 || t.id == 1594 || t.id == 2067 || t.id == 1611 || t.id == 1811 || t.id == 3006 || t.id == 3008 || (gtogFed_ && t.id == 1595))) { if (t.target) modelledTargets_.insert(t.target); if (t.center) modelledTargets_.insert(t.center); }
        std::set<int> other;
        for (const TrigDef& t : trigs_) {
            if (ignT(t)) continue;

            if (!(runsOld(t) && t.id != 3006)) { otherBase_.insert(t.target); if (t.center) otherBase_.insert(t.center); }
            if (modelledT(t)) continue;
            if (g_e9cOn) { g_e9cUnrunIds[t.target].insert(t.id); if (t.center) g_e9cUnrunIds[t.center].insert(t.id); }
            if (const auto* ei = editInfoOf(t); ei && ei->second) {
                for (const auto& kv : areaDefs_) { const auto fx = areaFx_.find(kv.first); if (fx != areaFx_.end() && (fx->second == ei->first || ei->first <= 0)) other.insert(kv.second.target); }
                continue;
            }

            if (t.id == 3024) {
                for (const auto& kv : areaDefs_) { const auto fx = areaFx_.find(kv.first); if (fx == areaFx_.end() || fx->second == t.target) other.insert(kv.second.target); }
                continue;
            }
            if (seenToFire(t)) { lateTrig_.mut().insert(t.uid); continue; }
            other.insert(t.target);

            if (t.center && t.id != 1347) other.insert(t.center);
        }

        for (const TrigDef& sp : trigs_) {
            if (sp.id != 1268 || sp.remapTo.empty()) continue;
            forSpawnRemap(sp, [&](const TrigDef& t, int g, bool) {
                if (!ignT(t) && !modelledT(t)) other.insert(g);
            });
        }

        for (const TrigDef& t : trigs_) {
            if (ignT(t) || modelledT(t) || t.id == 1049 || t.id == 3024) continue;
            if (const auto* ei = editInfoOf(t); ei && ei->second) continue;
            if (t.id == 1616 && !t.touch && !t.spawn && (t.chan == 0 || chanModel_)) continue;
            for (const auto& kv : areaDefs_) {
                const auto bi = byUid.find(kv.first);
                if (bi == byUid.end()) continue;
                for (int g : objs[bi->second].groups) if (g == t.target) { other.insert(kv.second.target); break; }
            }
        }
        if (uncoveredAreasOn) {

            int curUa = 0;
            auto addUid = [&](int uid) { uncoveredObjs_.insert(uid); uncoveredObjBy_.emplace(uid, curUa); };
            for (const auto& ua : uncoveredAreas_) {
                if (ua.second < 1) continue;
                curUa = ua.first;
                { const auto ti = trigByUid_.find(ua.first);
                  if (ti != trigByUid_.end() && seenToFire(trigs_[ti->second])) {
                      std::vector<int>& v = lateAreaObjs_.mut()[ua.first];
                      for (int ai : {ua.second - 1, ua.second}) { const auto ar = areaArrays_.find(ai); if (ar != areaArrays_.end()) v.insert(v.end(), ar->second.begin(), ar->second.end()); }
                      const auto dk = areaDicts_.find(ua.second + 1);
                      if (dk != areaDicts_.end()) for (const auto& kv : dk->second) v.insert(v.end(), kv.second.begin(), kv.second.end());
                      lateTrig_.mut().insert(ua.first);
                      continue;
                  } }
                for (int ai : {ua.second - 1, ua.second}) { const auto ar = areaArrays_.find(ai); if (ar != areaArrays_.end()) for (int u : ar->second) addUid(u); }
                const auto dk = areaDicts_.find(ua.second + 1);
                if (dk != areaDicts_.end()) for (const auto& kv : dk->second) for (int kid : kv.second) addUid(kid);
            }
        }

        for (bool more = true; more;) {
            more = false;
            for (const TrigDef& t : trigs_) {
                size_t li = 0;
                if (t.id != 1347 || !modelledT(t) || other.count(t.target) || !centreIndex(t.center, t.ctrCol, t.ctrObj, li)) continue;
                bool bad = !uncoveredObjs_.empty() && uncoveredObjs_.count(objs[li].uid) > 0;
                for (int g : objs[li].groups) bad = bad || other.count(g) > 0;
                if (bad) { other.insert(t.target); more = true; }
            }
            if (g_collEvent) {
                for (const TrigDef& t : trigs_) {
                    if (t.id != 1815 || !t.collPlayer || !modelledT(t) || other.count(t.target)) continue;
                    bool bad = false;
                    for (const CollBlock& b : collBlocks) {
                        if (b.blockId != t.collB) continue;
                        const auto bi = byUid.find(b.uid);
                        if (bi == byUid.end()) continue;
                        bad = bad || (!uncoveredObjs_.empty() && uncoveredObjs_.count(b.uid) > 0);
                        for (int g : objs[bi->second].groups) bad = bad || other.count(g) > 0;
                    }
                    if (bad) { other.insert(t.target); ++contactUncovered; more = true; }
                }
            }
            if (g_areaCentreCover) {
                for (const auto& kv : areaDefs_) {
                    const AreaDef& a = kv.second;
                    if (a.special != 0 || !modelled_.count(kv.first)) continue;
                    const auto cm = members.find(a.center);
                    if (cm == members.end() || cm->second.empty()) continue;
                    const size_t c = cm->second.front();
                    bool bad = !uncoveredObjs_.empty() && uncoveredObjs_.count(objs[c].uid) > 0;
                    for (int g : objs[c].groups) bad = bad || other.count(g) > 0;
                    if (!bad) continue;
                    auto addUid = [&](int uid) { if (uncoveredObjs_.insert(uid).second) { uncoveredObjBy_.emplace(uid, kv.first); ++areaCentreTaken; more = true; } };
                    if (a.index < 1) { const auto m = members.find(a.target); if (m != members.end()) for (size_t i : m->second) addUid(objs[i].uid); continue; }
                    for (int ai : {a.index - 1, a.index}) { const auto ar = areaArrays_.find(ai); if (ar != areaArrays_.end()) for (int u : ar->second) addUid(u); }
                    const auto dk = areaDicts_.find(a.index + 1);
                    if (dk != areaDicts_.end()) for (const auto& pk : dk->second) for (int u : pk.second) addUid(u);
                }
            }
        }
        if (g_collEvent && contactUncovered) std::printf("trigshadow: --collevent: %lld P1 Collision trigger(s) with a block out of coverage: their target group is too (what that group goes on to spawn is not followed)\n", contactUncovered);
        if (g_areaCentreCover) std::printf("trigshadow: --areacentrecover: %lld object(s) out of coverage through an Area's uncovered centre object\n", areaCentreTaken);
        other_ = other;
        for (int g : other) uncoveredGroups_.insert(g);

        for (size_t i = 0; i < trigs_.size(); ++i)
            if (!trigs_[i].touch && !trigs_[i].spawn && (trigs_[i].chan == 0 || chanModel_)) chanQ_.mut()[trigs_[i].chan].push_back(i);

        std::map<int, std::pair<int, int>> chanDir;
        for (const TrigDef& y : trigs_)
            if (y.id == 2900 && y.rgSwarm && y.rgSwch >= 0 && !(g_chanDirPlain && (y.touch || y.spawn))) {
                const auto di = chanDir.find(y.rgSwch);
                if (di == chanDir.end() || y.uid < di->second.first) chanDir[y.rgSwch] = std::make_pair(y.uid, g_chanDirPlain && y.rgSortDir ? y.rgSortDir : y.rgDir);
            }
        for (auto& kv : chanQ_) {
            const auto di = chanDir.find(kv.first);
            const int d = di != chanDir.end() ? di->second.second : 4;
            auto axis = [d](const TrigDef& y) { return d == 1 ? y.cy : d == 2 ? -y.cy : d == 3 ? -y.cx : y.cx; };
            std::sort(kv.second.begin(), kv.second.end(), [&](size_t a, size_t b) {
                const TrigDef &x = trigs_[a], &z = trigs_[b];
                if (x.ord != z.ord) return x.ord < z.ord;
                const int ka = (int)((float)x.ord + (float)axis(x)), kb = (int)((float)z.ord + (float)axis(z));
                return ka != kb ? ka < kb : x.uid < z.uid;
            });
        }
    }
    const std::vector<TrigDef>& triggers() const { return trigs_; }

    std::vector<int> randomOffUids() const {
        std::set<int> gs;
        for (const TrigDef& x : trigs_) {
            if (x.id != 1049 || !x.spawn || x.togon == 1 || modelled_.count(x.uid)) continue;
            const auto b = spawnBlockers_.find(x.uid);
            if (b == spawnBlockers_.end() || !(b->second.count(1912) || b->second.count(2068))) continue;
            gs.insert(x.target);
        }
        std::vector<int> r;
        for (int g : gs) {
            const auto m = members.find(g);
            if (m != members.end()) for (size_t i : m->second) r.push_back(objs[i].uid);
        }
        return r;
    }

    const std::vector<size_t>* chanQueue(int chan) const { const auto qi = chanQ_.find(chan); return qi == chanQ_.end() ? nullptr : &qi->second; }
    size_t chanCursor(int chan) const { const auto ci = chanIdx_.find(chan); return ci == chanIdx_.end() ? 0 : ci->second; }
    int activeChan() const { return activeChan_; }
    bool travelsVertical() const { return vertical_; }

    bool groupReadsPlayerLock(int g, int* via = nullptr) const {
        std::set<int> lockTargets;
        for (const TrigDef& t : trigs_) if (t.lockPlayer || t.lockPX || t.lockPY) lockTargets.insert(t.target);
        if (lockTargets.empty()) return false;
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        for (size_t i : mi->second) for (int gg : objs[i].groups) if (lockTargets.count(gg)) { if (via) *via = gg; return true; }
        return false;
    }

    bool groupReadsPlayerLockY(int g, int* via = nullptr) const {
        std::set<int> lockTargets;
        for (const TrigDef& t : trigs_) if (t.lockPY) lockTargets.insert(t.target);
        if (lockTargets.empty()) return false;
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        for (size_t i : mi->second) for (int gg : objs[i].groups) if (lockTargets.count(gg)) { if (via) *via = gg; return true; }
        return false;
    }

    bool groupReadsCamY(int g) const {
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        std::set<int> ys;
        for (const TrigDef& t : trigs_) if (t.lockCam && t.lockCY) ys.insert(t.target);
        if (ys.empty()) return false;
        for (size_t i : mi->second) for (int gg : objs[i].groups) if (ys.count(gg)) return true;
        return false;
    }
    bool groupReadsCamera(int g, int* via = nullptr) const {
        std::set<int> camTargets;
        for (const auto& kv : areaDefs_) if (kv.second.special <= -3) camTargets.insert(kv.second.target);
        for (const TrigDef& t : trigs_) if (t.lockCam) camTargets.insert(t.target);
        if (camTargets.empty()) return false;
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        for (size_t i : mi->second) for (int gg : objs[i].groups) if (camTargets.count(gg)) { if (via) *via = gg; return true; }
        return false;
    }

    int groupCameraReader(int g, int* via = nullptr) const {
        const auto mi = members.find(g);
        if (mi == members.end()) return 0;
        std::set<int> hard, soft;

        for (const auto& kv : areaDefs_) if (kv.second.special <= -3) ((kv.second.dirType == 1 && kv.second.special >= -11) ? soft : hard).insert(kv.second.target);
        for (const TrigDef& t : trigs_) if (t.lockCam) (t.camLockOk ? soft : hard).insert(t.target);
        int r = 0;
        for (size_t i : mi->second) for (int gg : objs[i].groups) {
            if (hard.count(gg)) { if (via) *via = gg; return 1; }
            if (soft.count(gg)) { if (!r && via) *via = gg; r = 2; }
        }
        return r;
    }

    bool groupTouchBoxMoved(int g, int* touchUid = nullptr, int* moveUid = nullptr) const {
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        std::map<int, int> moveOf;
        for (const TrigDef& t : trigs_) if (t.id == 901 && !t.touch) moveOf.emplace(t.target, t.uid);
        if (moveOf.empty()) return false;
        std::set<int> tgs;
        for (size_t i : mi->second) tgs.insert(objs[i].groups.begin(), objs[i].groups.end());
        for (const TrigDef& t : trigs_) {
            if (!t.touch || ignT(t) || !tgs.count(t.target)) continue;
            const auto bi = byUid.find(t.uid);
            if (bi == byUid.end()) continue;
            for (int h : objs[bi->second].groups) {
                const auto mv = moveOf.find(h);
                if (mv != moveOf.end()) { if (touchUid) *touchUid = t.uid; if (moveUid) *moveUid = mv->second; return true; }
            }
        }
        return false;
    }

    bool groupTouchBehind(int g, double x0, int* touchUid = nullptr) const {
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        std::set<int> tgs;
        for (size_t i : mi->second) tgs.insert(objs[i].groups.begin(), objs[i].groups.end());
        for (const TrigDef& t : trigs_) {
            if (!t.touch || (t.id != 901 && t.id != 1346 && t.id != 1049) || !tgs.count(t.target)) continue;
            if (t.cx + 15.0 < x0) { if (touchUid) *touchUid = t.uid; return true; }
        }
        return false;
    }

    bool groupGateTouchBehind(int g, double x0, int* gateUid = nullptr, int* moveUid = nullptr) const {
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        std::set<int> tgs;
        for (size_t i : mi->second) tgs.insert(objs[i].groups.begin(), objs[i].groups.end());
        for (const TrigDef& m : trigs_) {
            if (!tgs.count(m.target) || (m.id != 901 && m.id != 1346 && m.id != 2067 && m.id != 3006 && m.id != 3008)) continue;
            const auto bi = byUid.find(m.uid);
            if (bi == byUid.end()) continue;
            for (const TrigDef& t : trigs_) {
                if (!t.touch || t.uid == m.uid || t.cx + 15.0 >= x0) continue;
                for (int h : objs[bi->second].groups) if (h == t.target) { if (gateUid) *gateUid = t.uid; if (moveUid) *moveUid = m.uid; return true; }
            }
        }
        return false;
    }

    std::vector<int> touchBehindUids(int g, double x0) const {
        std::vector<int> r;
        const auto mi = members.find(g);
        if (mi == members.end()) return r;
        std::set<int> tgs;
        for (size_t i : mi->second) tgs.insert(objs[i].groups.begin(), objs[i].groups.end());
        const auto add = [&](int u) { if (std::find(r.begin(), r.end(), u) == r.end()) r.push_back(u); };
        for (const TrigDef& t : trigs_)
            if (t.touch && (t.id == 901 || t.id == 1346 || t.id == 1049) && tgs.count(t.target) && t.cx + 15.0 < x0) add(t.uid);
        for (const TrigDef& m : trigs_) {
            if (!tgs.count(m.target) || (m.id != 901 && m.id != 1346 && m.id != 2067 && m.id != 3006 && m.id != 3008)) continue;
            const auto bi = byUid.find(m.uid);
            if (bi == byUid.end()) continue;
            for (const TrigDef& t : trigs_) {
                if (!t.touch || t.uid == m.uid || t.cx + 15.0 >= x0) continue;
                for (int h : objs[bi->second].groups) if (h == t.target) { add(t.uid); break; }
            }
        }
        return r;
    }

    bool touchBoxRidesMover(int uid) const {
        const auto bi = byUid.find(uid);
        if (bi == byUid.end()) return false;
        std::set<int> acted;
        for (const TrigDef& t : trigs_) if (!t.touch && (t.id == 901 || t.id == 1346 || t.id == 2067 || t.id == 3006 || t.id == 3008 || t.id == 3007)) { acted.insert(t.target); if (t.center) acted.insert(t.center); }
        for (const auto& kv : areaDefs_) { acted.insert(kv.second.target); }
        for (int h : objs[bi->second].groups) if (acted.count(h)) return true;
        return false;
    }
    const TrigDef* triggerByUid(int uid) const { const auto it = trigByUid_.find(uid); return it == trigByUid_.end() ? nullptr : &trigs_[it->second]; }

    bool camLockBlind = false;

    std::set<int> blockersOf(int uid) const {
        std::set<int> r;
        static const std::set<int> kAct = {1268, 1611, 1811, 1815, 1817, 1912, 2068, 3604, 3607, 3608, 3609, 3614, 3615, 1595, 1594, 1598, 1614, 3640, 3643};
        const auto bi = byUid.find(uid);
        if (bi == byUid.end()) return r;
        if (unknownActivators) r.insert(-1);
        for (const TrigDef& y : trigs_) {
            if (!kAct.count(y.id) || modelled_.count(y.uid) || (g_shadowParticle && y.id == 3608)) continue;
            for (int g : objs[bi->second].groups) if (g == y.target || ((y.id == 3620 || y.id == 3609 || y.id == 1912) && g == y.center) || ((y.id == 3607 || y.id == 2068) && namesGroup(y, g))) { r.insert(y.id); break; }
        }
        return r;
    }

    bool lockActive() const { for (const Cmd& c : cmds_) if ((c.lockPX || c.lockPY) && !c.done) return true; return false; }
    size_t activeCommands() const { return cmds_.size(); }
    size_t queued() const { size_t n = 0; for (const auto& kv : chanQ_) n += kv.second.size(); return n; }
    size_t queueIndex() const { size_t n = 0; for (const auto& kv : chanIdx_) n += kv.second; return n; }

    void setChannelModel(bool b) { chanModel_ = b; }
    bool channelModel() const { return chanModel_; }

    bool coveredObjectBase(size_t i) const {
        for (int g : objs[i].groups) if (otherBase_.count(g)) return false;
        return true;
    }

    bool isFedSpawn(int uid) const { return fedSpawn_.count(uid) > 0; }

    bool actedOnByModelled(size_t i) const {
        for (int g : objs[i].groups) if (modelledTargets_.count(g)) return true;
        return false;
    }
    std::set<std::string> fedReasonsOfObject(size_t i) const {
        std::set<std::string> r;
        for (int g : objs[i].groups) { const auto it = fedGroupReasons_.find(g); if (it != fedGroupReasons_.end()) r.insert(it->second.begin(), it->second.end()); }
        return r;
    }
    bool touchFedObject(size_t i) const {
        for (int g : objs[i].groups) if (touchFedGroups_.count(g)) return true;
        return false;
    }
    int triggerIndex(int uid) const { const auto it = trigByUid_.find(uid); return it == trigByUid_.end() ? -1 : (int)it->second; }
    int uncoveredBy(int uid) const { const auto it = uncoveredObjBy_.find(uid); return it == uncoveredObjBy_.end() ? 0 : it->second; }

    std::string whyUncovered(size_t i) const {
        std::string r;
        if (!uncoveredObjs_.empty() && uncoveredObjs_.count(objs[i].uid)) { const auto b = uncoveredObjBy_.find(objs[i].uid); r += "area-array(area uid " + std::to_string(b == uncoveredObjBy_.end() ? 0 : b->second) + ")"; }
        for (int g : objs[i].groups) if (uncoveredGroups_.count(g)) r += (r.empty() ? "" : "+") + std::string("group ") + std::to_string(g);
        return r;
    }
    bool coveredObject(size_t i) const {
        if (!uncoveredObjs_.empty() && uncoveredObjs_.count(objs[i].uid)) return false;
        for (int g : objs[i].groups) if (uncoveredGroups_.count(g)) return false;
        return true;
    }

    bool supplyCentre = false;
    bool timeCover = false;
    SharedConst<std::set<int>> lateTrig_;
    SharedConst<std::unordered_map<int, std::vector<int>>> lateAreaObjs_;
    long long lateFired = 0;
    long long areaCentreTaken = 0;
    size_t lateCount() const { return lateTrig_.size(); }
    bool seenToFire(const TrigDef& t) const {
        if (!timeCover || t.touch || fedSpawn_.count(t.uid)) return false;
        if (t.spawn) return spawnSeen(t.uid);
        return (t.chan == 0 || chanModel_) && byUid.count(t.uid);
    }

    bool spawnSeen(int uid) const {
        const auto bi = byUid.find(uid);
        if (unknownActivators || !spawnModel || bi == byUid.end() || fedSpawn_.count(uid)) return false;
        for (const TrigDef& y : trigs_) {
            if (!isActivator(y.id) || modelled_.count(y.uid)) continue;
            if (y.remap) return false;
            for (int g : objs[bi->second].groups) if (activates(y, g)) return false;
        }
        return true;
    }
    void lateFire(const TrigDef& t) {
        ++lateFired;
        const auto ai = lateAreaObjs_.find(t.uid);
        if (ai != lateAreaObjs_.end()) for (int u : ai->second) { const auto bi = byUid.find(u); if (bi != byUid.end()) setBlind(bi->second); }
        for (int g : {t.target, t.id == 1347 ? 0 : t.center}) {
            if (!g) continue;
            const auto m = members.find(g);
            if (m != members.end()) for (size_t i : m->second) setBlind(i);
        }
    }

    bool readsWhole(const TrigDef& t) const {
        int centre = t.center; bool ctrCol = t.ctrCol; int ctrObj = t.ctrObj;
        if (t.id == 3006 || t.id == 3008) {
            const auto ai = areaDefs_.find(t.uid);
            if (ai == areaDefs_.end() || ai->second.index >= 1) return true;
            if (ai->second.special != 0) return false;
            centre = ai->second.center; ctrCol = false;
        } else if (t.id != 1346 && t.id != 2067) return true;
        size_t ci = 0;
        if (centre <= 0 || centre == t.target || !centreIndex(centre, ctrCol, ctrObj, ci)) return true;
        return !coveredObject(ci);
    }
    bool partialSupplyOk(int g, int* via = nullptr) const {
        const auto mi = members.find(g);
        if (mi == members.end()) return false;
        std::set<int> seen;
        for (size_t i : mi->second) {
            if (!coveredObject(i)) continue;
            for (int h : objs[i].groups) {
                if (!seen.insert(h).second) continue;
                const auto hm = members.find(h);
                if (hm == members.end()) continue;
                bool hasUncovered = false;
                for (size_t j : hm->second) if (!coveredObject(j)) { hasUncovered = true; break; }
                if (!hasUncovered) continue;
                for (const TrigDef& t : trigs_) {
                    if (!modelled_.count(t.uid)) continue;
                    bool wholeReader = t.target == h && (t.id == 1346 || t.id == 2067 || t.id == 3006 || t.id == 3007 || t.id == 3008);
                    if (wholeReader && supplyCentre && !readsWhole(t)) wholeReader = false;
                    if (wholeReader || (t.center == h && t.center != 0)) { if (via) *via = h; return false; }
                }

                for (const TrigDef& t : trigs_) {
                    if (!modelled_.count(t.uid) || t.id != 901 || !t.mvtgt) continue;
                    bool reads = t.target == h || t.tmodctr == h;
                    if (!reads)
                        for (const TrigDef& sp : trigs_) {
                            if (sp.id != 1268 || !sp.remap) continue;
                            for (const auto& pr : sp.remapTo) if (pr.second == h && (pr.first == t.target || pr.first == t.tmodctr)) reads = true;
                        }
                    if (reads) { if (via) *via = h; std::printf("movetoreads: group %d is left on the recording: Move-To uid %d reads group %d, which holds a member the shadow does not place\n", g, t.uid, h); return false; }
                }
            }
        }
        return true;
    }

    std::set<int> moverTargetGroups() const {
        std::set<int> r;
        const auto mover = [](int id) { return id == 901 || id == 1346 || id == 1347 || id == 2067 || id == 3006 || id == 3008 || id == 1049 || id == 1594; };
        for (const TrigDef& t : trigs_) if (t.target && modelled_.count(t.uid) && mover(t.id)) r.insert(t.target);

        for (const TrigDef& sp : trigs_) {
            if (sp.id != 1268 || !sp.remapOk || sp.remapTo.empty()) continue;
            forSpawnRemap(sp, [&](const TrigDef& t, int g, bool centre) {
                if (!centre && modelledT(t) && mover(t.id)) r.insert(g);
            });
        }
        return r;
    }

    Cam cam;
    bool floatRotate = true;
    std::vector<std::pair<int, int>> unlistedActivators;
    bool unknownActivators = false;
    bool spawnModel = true;
    bool spawnGroupBySource = false;
    int spawnPhase = 2;
    bool uncoveredAreasOn = true;
    bool rotFloat = true;
    bool nestedRemap = true;
    bool remapMainObj = true;
    bool spawnDelayRemap = true;
    bool sectionWindow = true;
    int areaPhase = 1;
    long long stepNo_ = 0;

    void step(long long t, double px, double py = 0.0, bool pyKnown = true) {
        pyKnown_ = pyKnown;
        stepNo_ = t;
        const bool firstStep = !havePrev_;
        if (firstStep && rngPinFirst_) rng_ = 0x48c67641ULL;
        while (!pendDraw_.empty() && pendDraw_.front() <= t) {
            pendDraw_.erase(pendDraw_.begin());
            const unsigned r15 = drawTriggerR15();
            if (g_randLogReplay && !g_randLogFile.empty()) if (FILE* lf = std::fopen(g_randLogFile.c_str(), "a")) { std::fprintf(lf, "%lld,0,3016,%u,0,%llu,advfollow\n", t, r15, (unsigned long long)(rng_ & 0xffffffffULL)); std::fclose(lf); }
        }

        levelTime_ += ((1.0 / kTicksPerSecond) * std::min(warp_, 1.0)) / warp_;
        const bool followsPrevTick = t == curTick_ + 1;
        curTick_ = t;
        curPx_ = px; curPy_ = py;

        spawnedStep_ = followsPrevTick ? std::move(spawnedNext_) : SpawnTick{};
        spawnedNext_ = {};
        evDone_.clear();
        if (spawnDelayRng_) updateSpawns();
        if (gtogFed_) {
            SpawnPhaseScope phase(spawnDedupePhase_, SpawnPhase::Head);
            const auto gi = gtogAt_.find(t);
            if (gi != gtogAt_.end()) for (const auto& e : gi->second) { toggleGroupTriggered(e.group, e.on, e.uid); ++groupToggleFed; }
        }
        if (!spawnDelayRng_ && spawnPhase == 0) updateSpawns();
        stepCommands();
        stepTimers();
        if (spawnPhase == 1) updateSpawns();
        if (!havePrev_) { prevPx_ = px; prevPy_ = py; prevCam_ = cam; prev2Cam_ = cam; havePrev_ = true; }
        if (areaPhase == 1) stepAreas(prevPx_, prevPy_);
        if (collisionModel) stepCollisions();
        fireItems(t);
        fireTouch(t, false);
        if (evFed_) { const auto ei = evAt_.find(t); if (ei != evAt_.end()) for (const GameEvt& e : ei->second) raiseEvent(e.ev, e.material, e.player); }
        double crossPx = px;
        { const auto ci = crossRef_.find(t); if (ci != crossRef_.end()) crossPx = ci->second; }
        checkSpawnObjects(t, crossPx, py);
        if (spawnPhase == 2) updateSpawns();
        fireTouch(t, true);
        fireSpawnFed(t);
        if (areaPhase == 0) stepAreas(prevPx_, prevPy_);
        if (!collAt_.empty()) { const auto ci = collAt_.find(t); if (ci != collAt_.end()) for (const auto& e : ci->second) playerContactLate(e.first, e.second); }
        prev2Px_ = prevPx_; prev2Py_ = prevPy_; havePrev2_ = havePrevAny_;
        prev2Cam_ = prevCam_; prevPx_ = px; prevPy_ = py; prevCam_ = cam; havePrevAny_ = true;
        if (firstStep && rngPinFirst_) rng_ = 0;
    }
    long long groupToggleFed = 0;
    size_t areasActive() const { return areaInsts_.size(); }

    uint64_t dynHash(bool withPlayer = true) const {
        auto mix = [](uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; };
        auto bits = [](double d) { uint64_t u; std::memcpy(&u, &d, 8); return u; };
        auto bitsf = [](float d) { uint32_t u; std::memcpy(&u, &d, 4); return (uint64_t)u; };
        uint64_t h = 1469598103934665603ULL;
        for (const ObjState& o : objs) {
            h = mix(h, bits(o.x)); h = mix(h, bits(o.y)); h = mix(h, bits(o.rot));
            h = mix(h, (uint64_t)(uint32_t)o.counter); h = mix(h, bitsf(o.ax)); h = mix(h, bitsf(o.ay)); h = mix(h, (uint64_t)o.areaStamp);
        }
        uint64_t s = 0;
        for (const auto& kv : groupBit) s += mix((uint64_t)(uint32_t)kv.first, kv.second ? 1 : 2);
        h = mix(h, s);
        h = mix(h, (controlsDisabled[0] ? 1 : 0) | (controlsDisabled[1] ? 2 : 0) | (playerHidden ? 4 : 0));
        for (const auto& kv : chanIdx_) { h = mix(h, (uint64_t)(uint32_t)kv.first); h = mix(h, (uint64_t)kv.second); }
        h = mix(h, (uint64_t)(uint32_t)activeChan_); h = mix(h, bits(warp_));
        bool lockedCmd = false;
        for (const Cmd& c : cmds_) {
            h = mix(h, c.trig); h = mix(h, (c.rotate ? 1 : 0) | (c.skip ? 2 : 0) | (c.done ? 4 : 0) | (c.paused ? 8 : 0) | (c.lockPX ? 16 : 0) | (c.lockPY ? 32 : 0) | (c.lockCX ? 64 : 0) | (c.lockCY ? 128 : 0) | (c.follow ? 256 : 0));
            h = mix(h, bits(c.dx)); h = mix(h, bits(c.dy)); h = mix(h, bits(c.total)); h = mix(h, bits(c.dur)); h = mix(h, bitsf(c.el));
            h = mix(h, bits(c.lastX)); h = mix(h, bits(c.lastY)); h = mix(h, bits(c.lastR)); h = mix(h, bits(c.time));
            lockedCmd = lockedCmd || c.lockPX || c.lockPY || c.lockCX || c.lockCY;
        }
        s = 0;
        for (int u : spawnedOnce_) s += mix((uint64_t)(uint32_t)u, 7);
        h = mix(h, s);
        if (!watchOnce_.empty()) { uint64_t w = 0; for (int u : watchOnce_) w += mix((uint64_t)(uint32_t)u, 11); h = mix(h, w); }
        for (const auto& kv : timers_) { uint64_t tb; std::memcpy(&tb, &kv.second.time, 8); uint64_t sb; std::memcpy(&sb, &kv.second.stop, 8); uint32_t mb; std::memcpy(&mb, &kv.second.mod, 4); h = mix(mix(mix(mix(h, (uint64_t)(uint32_t)kv.first), tb), sb), (uint64_t)mb | ((uint64_t)(kv.second.running ? 1 : 0) << 32) | ((uint64_t)(kv.second.stopOn ? 1 : 0) << 33) | ((uint64_t)(kv.second.ignoreTW ? 1 : 0) << 34) | ((uint64_t)(kv.second.paused ? 1 : 0) << 35)); h = mix(mix(h, (uint64_t)(uint32_t)kv.second.target), kv.second.seq); }
        { uint64_t sq = 0; for (const auto& kv : seq_) { uint64_t e = mix((uint64_t)kv.first, (uint64_t)(uint32_t)kv.second.idx); uint32_t lb; std::memcpy(&lb, &kv.second.lastT, 4); sq += mix(e, lb); } h = mix(h, sq); }
        h = mix(h, (uint64_t)pendLen_);
        h = mix(h, (uint64_t)pendDraw_.size());
        h = mix(h, rng_);
        for (const CollAction& a : collActions_) { h = mix(h, (uint64_t)(uint32_t)a.trigUid); }
        s = 0;
        for (const auto& kv : collActive_) s += mix((uint64_t)(uint32_t)kv.first.first * 100003u + (uint32_t)kv.first.second, 11);
        h = mix(h, s);
        for (size_t i = 0; i < pendLen_ && i < pending_.size(); ++i) {
            const PendingSpawn& p = pending_[i];
            h = mix(h, (uint64_t)(uint32_t)p.group); h = mix(h, (uint64_t)(uint32_t)p.objUid); h = mix(h, bits(p.delay)); h = mix(h, bits(p.time));
            h = mix(h, (p.ordered ? 1 : 0) | (p.done ? 2 : 0) | (p.paused ? 4 : 0)); h = mix(h, (uint64_t)(uint32_t)p.trigUid);
            if (p.remap.origin) h = mix(h, (uint64_t)(uint32_t)p.remap.origin);
            for (const auto& kv : p.remap.groups) h = mix(h, ((uint64_t)(uint32_t)kv.first << 32) | (uint32_t)kv.second);
        }
        if (haveSpawnDedupeState()) {
            const Hash2 spawnSeen = spawnDedupeHash();
            h = mix(h, spawnSeen.a); h = mix(h, spawnSeen.b);
        }
        for (int u : areaInsts_) h = mix(h, (uint64_t)(uint32_t)u);
        s = 0;
        for (const auto& kv : areaDefs_) s += mix(mix((uint64_t)(uint32_t)kv.first, bits(kv.second.len)), mix(bits(kv.second.off), mix(bits(kv.second.deadzone), mix(bits(kv.second.moveX), bits(kv.second.moveY)))));
        for (const auto& kv : areaDefs_) if (kv.second.anyVar()) s += mix((uint64_t)(uint32_t)kv.first, mix(mix(bits(kv.second.lenV), bits(kv.second.offV)), mix(mix(bits(kv.second.offYV), bits(kv.second.moveXV)), mix(bits(kv.second.moveYV), mix(bits(kv.second.moveDistV), bits(kv.second.angleV))))));
        h = mix(h, s);
        s = 0;
        for (const auto& kv : areaTrans_)
            for (const auto& sl : kv.second) s += mix(mix((uint64_t)(uint32_t)kv.first, (uint64_t)(uint32_t)sl.first), mix(bitsf(sl.second.start), mix(bitsf(sl.second.end), mix(bitsf(sl.second.dur), bitsf(sl.second.el)))));
        h = mix(h, s);
        h = mix(h, (uint64_t)areaStep_);
        {

            uint64_t si = 0; bool any = false;
            for (const auto& kv : itemCount_) if (kv.second != 0) { si += mix(mix((uint64_t)(uint32_t)kv.first, (uint64_t)(uint32_t)kv.second), 17); any = true; }
            for (const auto& kv : countReg_) for (const CountEntry& e : kv.second) { si += mix(mix(mix((uint64_t)(uint32_t)kv.first, (uint64_t)(uint32_t)e.target), mix((uint64_t)(uint32_t)e.last, (uint64_t)(uint32_t)e.group)), (uint64_t)((e.multi ? 1 : 0) | (e.activate ? 2 : 0)) | ((uint64_t)(uint32_t)e.trigUid << 8)); any = true; }
            for (int p : persistItems_) { si += mix((uint64_t)(uint32_t)p, 19); any = true; }
            if (any) h = mix(h, si);
        }
        if (!evListen_.empty()) {
            uint64_t se = 0x4576;
            for (const EvListener& L : evListen_) se = mix(mix(se, (uint64_t)(uint32_t)L.ev | ((uint64_t)(uint32_t)L.key << 32)), (uint64_t)(uint32_t)L.target | ((uint64_t)(uint32_t)L.trigUid << 32));
            h = mix(h, se);
        }
        if (withPlayer && (!areaInsts_.empty() || lockedCmd)) { h = mix(h, bits(prevPx_)); h = mix(h, bits(prevPy_)); h = mix(h, bits(curPx_)); h = mix(h, bits(curPy_)); }
        return h;
    }

    size_t dynPrivBytes() const {
        size_t n = cmds_.size() * sizeof(Cmd) + pendLen_ * sizeof(PendingSpawn) + areaInsts_.size() * sizeof(int) + chanIdx_.size() * 16 + groupBit.size() * 8 + spawnedOnce_.size() * 8;
        for (const auto& kv : areaTrans_) n += kv.second.size() * (sizeof(AreaTrans) + 8);
        return n + 96;
    }

    static Hash2 objsHash(const CowPages<ObjState>& o) {
        return o.pagesHash([](const ObjState* p, size_t n, Hash2& g) {
            for (size_t i = 0; i < n; ++i, ++p) {
                g.addD(p->x); g.addD(p->y); g.addD(p->rot); g.add((uint64_t)(uint32_t)p->counter | (p->blind ? (1ULL << 32) : 0) | (p->blindArea ? (1ULL << 33) : 0));
                g.addF2(p->ax, p->ay); g.addF2(p->asx, p->asy); g.addF2(p->osx, p->osy); g.add((uint64_t)p->areaStamp);
            }
        });
    }
    Hash2 contentHash() const {
        Hash2 h;
        h.addH(objsHash(objs));
        uint64_t sa = 0, sb = 0;
        for (const auto& kv : groupBit) { Hash2 e; e.add((uint64_t)(uint32_t)kv.first); e.add(kv.second ? 1 : 2); e.sumInto(sa, sb); }
        h.add(0x6701); h.add(sa); h.add(sb); h.add((uint64_t)groupBit.size());
        h.add((controlsDisabled[0] ? 1 : 0) | (controlsDisabled[1] ? 2 : 0) | (playerHidden ? 4 : 0) | (vertical_ ? 8 : 0) | (camLockBlind ? 16 : 0) | (havePrev_ ? 32 : 0));
        h.add(0x6702); for (const auto& kv : chanIdx_) { h.add((uint64_t)(uint32_t)kv.first); h.add((uint64_t)kv.second); }
        h.add(0x6703); for (const auto& kv : chanRev_) { h.add((uint64_t)(uint32_t)kv.first); h.add(kv.second ? 1 : 2); }
        h.add((uint64_t)(uint32_t)activeChan_); h.addD(warp_); h.addD(levelTime_); h.add(rng_);
        h.add(0x6704); h.add((uint64_t)cmds_.size());
        for (const Cmd& c : cmds_) {
            h.add((uint64_t)c.trig);
            h.add((c.rotate ? 1 : 0) | (c.scale ? 2 : 0) | (c.skip ? 4 : 0) | (c.done ? 8 : 0) | (c.paused ? 16 : 0) | (c.lockrot ? 32 : 0) | (c.ctrCol ? 64 : 0) | (c.lockCX ? 128 : 0) | (c.lockCY ? 256 : 0) | (c.lockPX ? 512 : 0) | (c.lockPY ? 1024 : 0) | (c.follow ? 2048 : 0) | (c.kf ? 4096 : 0));
            h.addD(c.sclX); h.addD(c.sclY); h.addD(c.lastE); h.addD(c.dx); h.addD(c.dy); h.addD(c.total); h.addD(c.dur); h.addD(c.rate); h.addF(c.el);
            h.addD(c.lastX); h.addD(c.lastY); h.addD(c.lastR); h.addD(c.modX); h.addD(c.modY); h.addD(c.time); h.add(c.kfSpawned);
            h.add((uint64_t)(uint32_t)c.kind | ((uint64_t)(uint32_t)c.target << 32)); h.add((uint64_t)(uint32_t)c.center | ((uint64_t)(uint32_t)c.uid << 32)); h.add((uint64_t)(uint32_t)c.id | ((uint64_t)(uint32_t)c.ctrObj << 32));
        }
        sa = sb = 0;
        for (int u : spawnedOnce_) { Hash2 e; e.add((uint64_t)(uint32_t)u); e.sumInto(sa, sb); }
        h.add(0x6705); h.add(sa); h.add(sb); h.add((uint64_t)spawnedOnce_.size());
        if (!watchOnce_.empty()) { h.add(0x670a); for (int u : watchOnce_) h.add((uint64_t)(uint32_t)u); }
        sa = sb = 0;
        h.add(0x6714); h.add((uint64_t)timers_.size());
        for (const auto& kv : timers_) { h.add((uint64_t)(uint32_t)kv.first); h.addF(kv.second.time); h.addF(kv.second.stop); h.addF((double)kv.second.mod); h.add((uint64_t)(kv.second.running ? 1 : 0) | (kv.second.stopOn ? 2 : 0) | (kv.second.ignoreTW ? 4 : 0) | (kv.second.paused ? 8 : 0)); h.add(kv.second.seq); h.add((uint64_t)(uint32_t)kv.second.target | ((uint64_t)(uint32_t)kv.second.trigUid << 32)); addSpawnRemapHash(h, kv.second.remap); }
        for (const auto& kv : seq_) { Hash2 e; e.add((uint64_t)kv.first); e.add((uint64_t)(uint32_t)kv.second.idx | (kv.second.has ? (1ULL << 32) : 0)); e.addF(kv.second.lastT); e.sumInto(sa, sb); }
        h.add(0x6706); h.add(sa); h.add(sb); h.add((uint64_t)seq_.size());
        h.add(0x6707); h.add((uint64_t)pendDraw_.size()); for (long long d : pendDraw_) h.add((uint64_t)d);

        h.add(0x6708); h.add((uint64_t)pendLen_); h.add((uint64_t)pending_.size());
        for (const PendingSpawn& p : pending_) {
            h.add((uint64_t)(uint32_t)p.group | ((uint64_t)(uint32_t)p.objUid << 32)); h.addD(p.delay); h.addD(p.time);
            h.add((p.ordered ? 1 : 0) | (p.done ? 2 : 0) | (p.paused ? 4 : 0) | ((uint64_t)(uint32_t)p.trigUid << 32));
            addSpawnRemapHash(h, p.remap);
        }
        if (haveSpawnDedupeState()) h.addH(spawnDedupeHash());
        h.add(0x6709); h.add((uint64_t)areaInsts_.size()); for (int u : areaInsts_) h.add((uint64_t)(uint32_t)u);
        sa = sb = 0;
        for (const auto& kv : areaDefs_) {
            const AreaDef& a = kv.second; Hash2 e;
            e.add((uint64_t)(uint32_t)kv.first); e.add((uint64_t)(uint32_t)a.uid | ((uint64_t)(uint32_t)a.target << 32)); e.add((uint64_t)(uint32_t)a.special | ((uint64_t)(uint32_t)a.center << 32));
            e.add((uint64_t)(uint32_t)a.dirType | ((uint64_t)(uint32_t)a.eInType << 32)); e.add((uint64_t)(uint32_t)a.eInBuf | ((uint64_t)(uint32_t)a.index << 32)); e.add((uint64_t)(uint32_t)a.eOutType | ((uint64_t)(uint32_t)a.eOutBuf << 32));
            e.add((a.inbound ? 1 : 0) | (a.twoDir ? 2 : 0) | (a.angleMode ? 4 : 0) | (a.eOutOn ? 8 : 0) | (a.scaleKind ? 16 : 0) | (a.relative ? 32 : 0));
            e.addD(a.len); e.addD(a.off); e.addD(a.modFront); e.addD(a.modBack); e.addD(a.deadzone); e.addD(a.moveX); e.addD(a.moveY); e.addD(a.eInRate); e.addD(a.moveDist); e.addD(a.eOutRate);
            e.addD(a.scaleX); e.addD(a.scaleY); e.addD(a.offY); e.addD(a.relFade); e.addD(a.angle);
            e.sumInto(sa, sb);
        }
        h.add(0x670a); h.add(sa); h.add(sb); h.add((uint64_t)areaDefs_.size());
        sa = sb = 0;
        for (const auto& kv : areaTrans_)
            for (const auto& sl : kv.second) {
                Hash2 e; e.add(((uint64_t)(uint32_t)kv.first << 32) | (uint32_t)sl.first);
                e.addF2(sl.second.start, sl.second.end); e.addF2(sl.second.dur, sl.second.el); e.addF(sl.second.rate); e.add((uint64_t)(uint32_t)sl.second.type | ((uint64_t)(uint32_t)sl.second.buf << 32));
                e.sumInto(sa, sb);
            }
        h.add(0x670b); h.add(sa); h.add(sb);
        sa = sb = 0;
        for (const auto& kv : areaEO_) {
            Hash2 e; e.add((uint64_t)(uint32_t)kv.first); e.add((uint64_t)(uint32_t)kv.second.step);
            e.addH(kv.second.stamp.pagesHash([](const int* v, size_t n, Hash2& g) { for (size_t i = 0; i < n; ++i) g.add((uint64_t)(uint32_t)v[i]); }));
            e.sumInto(sa, sb);
        }
        h.add(0x670c); h.add(sa); h.add(sb); h.add((uint64_t)areaEO_.size());
        h.add((uint64_t)areaStep_);
        h.add(0x670d); h.add((uint64_t)areaTouchedPrev_.size()); for (size_t i : areaTouchedPrev_) h.add((uint64_t)i);
        h.add(0x670e); h.add((uint64_t)collActions_.size());
        for (const CollAction& a : collActions_) { h.add((uint64_t)(uint32_t)a.hi | ((uint64_t)(uint32_t)a.lo << 32)); h.add((uint64_t)(uint32_t)a.target | ((uint64_t)(uint32_t)a.trigUid << 32)); h.add((a.activate ? 1 : 0) | (a.onExit ? 2 : 0)); }
        h.add(0x670f); h.add((uint64_t)collActive_.size());
        for (const auto& kv : collActive_) { h.add((uint64_t)(uint32_t)kv.first.first | ((uint64_t)(uint32_t)kv.first.second << 32)); h.add(kv.second ? 1 : 2); }
        sa = sb = 0;

        for (const auto& kv : itemCount_) if (kv.second != 0) { Hash2 e; e.add((uint64_t)(uint32_t)kv.first | ((uint64_t)(uint32_t)kv.second << 32)); e.sumInto(sa, sb); }
        h.add(0x6710); h.add(sa); h.add(sb);
        h.add(0x6714 + (uint64_t)persistItems_.size()); for (int p : persistItems_) h.add((uint64_t)(uint32_t)p);
        sa = sb = 0;
        for (const auto& kv : countReg_) {
            Hash2 e; e.add((uint64_t)(uint32_t)kv.first); e.add((uint64_t)kv.second.size());
            for (const CountEntry& c : kv.second) { e.add((c.multi ? 1 : 0) | (c.activate ? 2 : 0) | ((uint64_t)(uint32_t)c.last << 32)); e.add((uint64_t)(uint32_t)c.target | ((uint64_t)(uint32_t)c.group << 32)); e.add((uint64_t)(uint32_t)c.trigUid); }
            e.sumInto(sa, sb);
        }
        h.add(0x6711); h.add(sa); h.add(sb); h.add((uint64_t)countReg_.size());
        h.add(0x6712);
        for (auto it = touchAt_.upper_bound(curTick_); it != touchAt_.end(); ++it) { h.add((uint64_t)it->first); h.add((uint64_t)it->second.size()); for (int u : it->second) h.add((uint64_t)(uint32_t)u); }
        if (!evListen_.empty() || !evAt_.empty()) {
            h.add(0x6716); h.add((uint64_t)evListen_.size());
            for (const EvListener& L : evListen_) { h.add((uint64_t)(uint32_t)L.ev | ((uint64_t)(uint32_t)L.key << 32)); h.add((uint64_t)(uint32_t)L.target | ((uint64_t)(uint32_t)L.trigUid << 32)); addSpawnRemapHash(h, L.remap); }
            for (auto it = evAt_.upper_bound(curTick_); it != evAt_.end(); ++it) { h.add((uint64_t)it->first); h.add((uint64_t)it->second.size()); for (const GameEvt& e : it->second) { h.add((uint64_t)(uint32_t)e.ev | ((uint64_t)(uint32_t)e.material << 32)); h.add((uint64_t)(uint32_t)e.player); } }
        }
        if (!collAt_.empty()) for (auto it = collAt_.upper_bound(curTick_); it != collAt_.end(); ++it) { h.add(0x6717); h.add((uint64_t)it->first); h.add((uint64_t)it->second.size()); for (const auto& e : it->second) h.add((uint64_t)(uint32_t)e.first * 2 + (e.second ? 1 : 0)); }
        h.add(0x6713); h.add((uint64_t)itemAt_.size()); h.add((uint64_t)gtogAt_.size()); h.add((uint64_t)spawnAt_.size()); h.add((uint64_t)crossRef_.size()); h.add((uint64_t)lateAt_.size()); h.add((uint64_t)touchAt_.size());
        return h;
    }

    Hash2 trackHash() const {
        Hash2 h;
        h.addD(curPx_); h.addD(curPy_); h.addD(prevPx_); h.addD(prevPy_); h.addD(prev2Px_); h.addD(prev2Py_);
        h.add((havePrev_ ? 1 : 0) | (havePrev2_ ? 2 : 0) | (havePrevAny_ ? 4 : 0));
        for (const Cam* c : {&cam, &prevCam_, &prev2Cam_}) { h.addD(c->l); h.addD(c->b); h.addD(c->w); h.addD(c->h); h.add((c->ok ? 1 : 2) + (c->okY ? 4 : 0)); }
        return h;
    }

    long long lastStep() const { return stepNo_; }

    const char* worldDiff(const TrigShadow& o) const {
        const auto bd = [](double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; };
        const auto bf = [](float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; };
        if (objs.size() != o.objs.size()) return "objs.size";
        for (size_t i = 0; i < objs.size(); ++i) {
            const ObjState& a = objs[i]; const ObjState& b = o.objs[i];
            if (!bd(a.x, b.x) || !bd(a.y, b.y) || !bd(a.rot, b.rot) || a.counter != b.counter || a.blind != b.blind || a.blindArea != b.blindArea || !bf(a.ax, b.ax) || !bf(a.ay, b.ay)
                || !bf(a.asx, b.asx) || !bf(a.asy, b.asy) || !bf(a.osx, b.osx) || !bf(a.osy, b.osy) || a.areaStamp != b.areaStamp) return "objs";
        }
        if (groupBit != o.groupBit) return "groupBit";
        if (controlsDisabled[0] != o.controlsDisabled[0] || controlsDisabled[1] != o.controlsDisabled[1] || playerHidden != o.playerHidden || vertical_ != o.vertical_ || camLockBlind != o.camLockBlind || havePrev_ != o.havePrev_) return "switches";
        if (chanIdx_ != o.chanIdx_ || chanRev_ != o.chanRev_ || activeChan_ != o.activeChan_) return "channels";
        if (!bd(warp_, o.warp_) || !bd(levelTime_, o.levelTime_) || rng_ != o.rng_) return "clock/rng";
        if (cmds_.size() != o.cmds_.size()) return "cmds.size";
        for (size_t i = 0; i < cmds_.size(); ++i) {
            const Cmd& a = cmds_[i]; const Cmd& b = o.cmds_[i];
            if (a.trig != b.trig || a.rotate != b.rotate || a.scale != b.scale || a.skip != b.skip || a.done != b.done || a.paused != b.paused || a.lockrot != b.lockrot || a.ctrCol != b.ctrCol || a.lockCX != b.lockCX || a.lockCY != b.lockCY
                || a.lockPX != b.lockPX || a.lockPY != b.lockPY || a.follow != b.follow || a.kf != b.kf || !bd(a.sclX, b.sclX) || !bd(a.sclY, b.sclY) || !bd(a.lastE, b.lastE) || !bd(a.dx, b.dx) || !bd(a.dy, b.dy) || !bd(a.total, b.total) || !bd(a.dur, b.dur) || !bd(a.rate, b.rate)
                || !bf(a.el, b.el) || !bd(a.lastX, b.lastX) || !bd(a.lastY, b.lastY) || !bd(a.lastR, b.lastR) || !bd(a.modX, b.modX) || !bd(a.modY, b.modY) || !bd(a.time, b.time) || a.kfSpawned != b.kfSpawned || a.kind != b.kind || a.target != b.target || a.center != b.center
                || a.uid != b.uid || a.id != b.id || a.ctrObj != b.ctrObj) return "cmds";
        }
        if (spawnedOnce_ != o.spawnedOnce_) return "spawnedOnce";
        if (timers_.size() != o.timers_.size()) return "timers.size";
        for (const auto& kv : timers_) { const auto f = o.timers_.find(kv.first); if (f == o.timers_.end() || !bd(f->second.time, kv.second.time) || !bd(f->second.stop, kv.second.stop) || f->second.mod != kv.second.mod || f->second.running != kv.second.running || f->second.paused != kv.second.paused || f->second.seq != kv.second.seq || f->second.stopOn != kv.second.stopOn || f->second.ignoreTW != kv.second.ignoreTW || f->second.target != kv.second.target || f->second.trigUid != kv.second.trigUid || f->second.remap != kv.second.remap) return "timers"; }
        if (seq_.size() != o.seq_.size()) return "seq.size";
        for (const auto& kv : seq_) { const auto f = o.seq_.find(kv.first); if (f == o.seq_.end() || f->second.idx != kv.second.idx || f->second.has != kv.second.has || !bf(f->second.lastT, kv.second.lastT)) return "seq"; }
        if (pendDraw_ != o.pendDraw_) return "pendDraw";
        if (spawnLoopHalted_ != o.spawnLoopHalted_ || spawnedStep_ != o.spawnedStep_ || spawnedNext_ != o.spawnedNext_) return "spawn dedupe";
        if (pendLen_ != o.pendLen_ || pending_.size() != o.pending_.size()) return "pending.size";
        for (size_t i = 0; i < pending_.size(); ++i) {
            const PendingSpawn& a = pending_[i]; const PendingSpawn& b = o.pending_[i];
            if (a.group != b.group || a.objUid != b.objUid || !bd(a.delay, b.delay) || !bd(a.time, b.time) || a.ordered != b.ordered || a.done != b.done || a.paused != b.paused || a.trigUid != b.trigUid || a.remap != b.remap) return "pending";
        }
        if (areaInsts_ != o.areaInsts_) return "areaInsts";
        if (areaDefs_.size() != o.areaDefs_.size()) return "areaDefs.size";
        for (const auto& kv : areaDefs_) {
            const auto f = o.areaDefs_.find(kv.first); if (f == o.areaDefs_.end()) return "areaDefs";
            const AreaDef& a = kv.second; const AreaDef& b = f->second;
            if (a.uid != b.uid || a.target != b.target || a.special != b.special || a.center != b.center || a.dirType != b.dirType || a.eInType != b.eInType || a.eInBuf != b.eInBuf || a.index != b.index || a.eOutType != b.eOutType || a.eOutBuf != b.eOutBuf
                || a.inbound != b.inbound || a.twoDir != b.twoDir || a.angleMode != b.angleMode || a.eOutOn != b.eOutOn || a.scaleKind != b.scaleKind || a.relative != b.relative || !bd(a.len, b.len) || !bd(a.off, b.off) || !bd(a.modFront, b.modFront)
                || !bd(a.modBack, b.modBack) || !bd(a.deadzone, b.deadzone) || !bd(a.moveX, b.moveX) || !bd(a.moveY, b.moveY) || !bd(a.eInRate, b.eInRate) || !bd(a.moveDist, b.moveDist) || !bd(a.eOutRate, b.eOutRate) || !bd(a.scaleX, b.scaleX)
                || !bd(a.scaleY, b.scaleY) || !bd(a.offY, b.offY) || !bd(a.relFade, b.relFade) || !bd(a.angle, b.angle)) return "areaDefs";
        }
        if (areaTrans_.size() != o.areaTrans_.size()) return "areaTrans.size";
        for (const auto& kv : areaTrans_) {
            const auto f = o.areaTrans_.find(kv.first); if (f == o.areaTrans_.end() || f->second.size() != kv.second.size()) return "areaTrans";
            for (const auto& sl : kv.second) {
                const auto g = f->second.find(sl.first); if (g == f->second.end()) return "areaTrans";
                const AreaTrans& a = sl.second; const AreaTrans& b = g->second;
                if (!bf(a.start, b.start) || !bf(a.end, b.end) || !bf(a.dur, b.dur) || !bf(a.el, b.el) || !bf(a.rate, b.rate) || a.type != b.type || a.buf != b.buf) return "areaTrans";
            }
        }
        if (areaEO_.size() != o.areaEO_.size()) return "areaEO.size";
        for (const auto& kv : areaEO_) {
            const auto f = o.areaEO_.find(kv.first); if (f == o.areaEO_.end() || f->second.step != kv.second.step || f->second.stamp.size() != kv.second.stamp.size()) return "areaEO";
            for (size_t i = 0; i < kv.second.stamp.size(); ++i) if (kv.second.stamp[i] != f->second.stamp[i]) return "areaEO.stamp";
        }
        if (areaStep_ != o.areaStep_ || areaTouchedPrev_ != o.areaTouchedPrev_) return "areaStep/touched";
        if (collActions_.size() != o.collActions_.size()) return "collActions.size";
        for (size_t i = 0; i < collActions_.size(); ++i) { const CollAction& a = collActions_[i]; const CollAction& b = o.collActions_[i]; if (a.hi != b.hi || a.lo != b.lo || a.target != b.target || a.trigUid != b.trigUid || a.activate != b.activate || a.onExit != b.onExit) return "collActions"; }
        if (collActive_ != o.collActive_) return "collActive";
        for (auto a = collAt_.upper_bound(curTick_), b = o.collAt_.upper_bound(o.curTick_); a != collAt_.end() || b != o.collAt_.end(); ++a, ++b)
            if (a == collAt_.end() || b == o.collAt_.end() || *a != *b) return "collAt";
        for (const auto& kv : itemCount_) if (kv.second != 0) { const auto f = o.itemCount_.find(kv.first); if (f == o.itemCount_.end() || f->second != kv.second) return "itemCount"; }
        for (const auto& kv : o.itemCount_) if (kv.second != 0 && !itemCount_.count(kv.first)) return "itemCount";
        if (persistItems_ != o.persistItems_) return "persistItems";
        if (countReg_.size() != o.countReg_.size()) return "countReg.size";
        for (const auto& kv : countReg_) {
            const auto f = o.countReg_.find(kv.first); if (f == o.countReg_.end() || f->second.size() != kv.second.size()) return "countReg";
            for (size_t i = 0; i < kv.second.size(); ++i) { const CountEntry& a = kv.second[i]; const CountEntry& b = f->second[i]; if (a.multi != b.multi || a.activate != b.activate || a.last != b.last || a.target != b.target || a.group != b.group || a.trigUid != b.trigUid) return "countReg"; }
        }
        if (touchAt_ != o.touchAt_) return "touchAt";
        if (evListen_.size() != o.evListen_.size()) return "evListen.size";
        for (size_t i = 0; i < evListen_.size(); ++i) { const EvListener& a = evListen_[i]; const EvListener& b = o.evListen_[i]; if (a.ev != b.ev || a.key != b.key || a.target != b.target || a.trigUid != b.trigUid || a.remap != b.remap) return "evListen"; }
        if (evAt_.size() != o.evAt_.size()) return "evAt.size";
        for (auto a = evAt_.upper_bound(curTick_), b = o.evAt_.upper_bound(o.curTick_); a != evAt_.end() || b != o.evAt_.end(); ++a, ++b) {
            if (a == evAt_.end() || b == o.evAt_.end() || a->first != b->first || a->second.size() != b->second.size()) return "evAt";
            for (size_t i = 0; i < a->second.size(); ++i) if (a->second[i].ev != b->second[i].ev || a->second[i].material != b->second[i].material || a->second[i].player != b->second[i].player) return "evAt";
        }
        if (itemAt_ != o.itemAt_) return "itemAt";
        if (spawnAt_ != o.spawnAt_) return "spawnAt";
        if (crossRef_ != o.crossRef_) return "crossRef";
        if (lateAt_ != o.lateAt_) return "lateAt";
        if (gtogAt_.size() != o.gtogAt_.size()) return "gtogAt.size";
        for (auto a = gtogAt_.begin(), b = o.gtogAt_.begin(); a != gtogAt_.end(); ++a, ++b) {
            if (a->first != b->first || a->second.size() != b->second.size()) return "gtogAt";
            for (size_t i = 0; i < a->second.size(); ++i) if (a->second[i].group != b->second[i].group || a->second[i].on != b->second[i].on || a->second[i].uid != b->second[i].uid) return "gtogAt";
        }
        if (!bd(curPx_, o.curPx_) || !bd(curPy_, o.curPy_) || !bd(prevPx_, o.prevPx_) || !bd(prevPy_, o.prevPy_) || !bd(prev2Px_, o.prev2Px_) || !bd(prev2Py_, o.prev2Py_) || havePrev2_ != o.havePrev2_ || havePrevAny_ != o.havePrevAny_) return "track";
        const Cam* ca[3] = {&cam, &prevCam_, &prev2Cam_}; const Cam* cb[3] = {&o.cam, &o.prevCam_, &o.prev2Cam_};
        for (int i = 0; i < 3; ++i) if (!bd(ca[i]->l, cb[i]->l) || !bd(ca[i]->b, cb[i]->b) || !bd(ca[i]->w, cb[i]->w) || !bd(ca[i]->h, cb[i]->h) || ca[i]->ok != cb[i]->ok || ca[i]->okY != cb[i]->okY) return "cam";

        if (watchReach.size() != o.watchReach.size()) return "watchReach.size";
        if (watchOnce_ != o.watchOnce_) return "watchOnce";
        if (stepNo_ != o.stepNo_) return "stepNo";
        if (curTick_ != o.curTick_) return "curTick";
        return nullptr;
    }

    std::string copiedSizes() const {
        size_t trans = 0; for (const auto& kv : areaTrans_) trans += kv.second.size();
        size_t evStr = 0; for (const Event& e : events) evStr += e.raw.size();
        char b[640];
        std::snprintf(b, sizeof b, "groupBit %zu chanIdx %zu chanRev %zu cmds %zu seq %zu pendDraw %zu pending %zu spawnedOnce %zu areaDefs %zu areaEdits %zu areaTrans %zu areaEO %zu areaInsts %zu areaTouched %zu+%zu "
                      "collActions %zu collActive %zu itemCount %zu countReg %zu touchAt %zu itemAt %zu gtogAt %zu spawnAt %zu lateAt %zu crossRef %zu noop %zu unlisted %zu sclMoved %zu "
                      "events %zu (raw %zu B) gravChanges %zu ctrlChanges %zu hiddenChanges %zu spawnReach %zu spawnFires %zu",
                      groupBit.size(), chanIdx_.size(), chanRev_.size(), cmds_.size(), seq_.size(), pendDraw_.size(), pending_.size(), spawnedOnce_.size(), areaDefs_.size(), areaEdits_.size(), trans, areaEO_.size(), areaInsts_.size(),
                      areaTouchedPrev_.size(), areaTouchedCur_.size(), collActions_.size(), collActive_.size(), itemCount_.size(), countReg_.size(), touchAt_.size(), itemAt_.size(), gtogAt_.size(), spawnAt_.size(), lateAt_.size(),
                      crossRef_.size(), noopUids_.size(), unlistedActivators.size(), sclMoved.size(), events.size(), evStr, gravChanges.size(), ctrlChanges.size(), hiddenChanges.size(), spawnReach.size(), spawnFires.size());
        return b;
    }

    bool readsPlayerPlace() const {
        if (!areaInsts_.empty()) return true;
        for (const Cmd& c : cmds_) if (!c.done && (c.lockPX || c.lockPY)) return true;
        return false;
    }

    struct EvTick { bool fixed = true; double window = 0.0; int why = 0, whyUid = 0; };
    std::map<int, EvTick> evTickTable(const std::unordered_map<int, int>& objId) const {
        std::map<int, EvTick> r;
        static const std::set<int> visual = {29, 30, 32, 33, 104, 105, 744, 899, 900, 915, 1006, 1007, 1612, 1613, 3608, 1520, 1818, 1819};
        for (const TrigDef& root : trigs_) {
            if (root.id != 3604 || !root.evOk) continue;
            EvTick e;

            std::map<int, double> latest;
            std::set<int> onPath;
            const std::function<void(int, double)> walk = [&](int g, double at) {
                if (onPath.count(g)) { e.fixed = false; if (!e.why) e.why = 1268; return; }
                const auto seen = latest.find(g);
                if (seen != latest.end() && seen->second >= at) return;
                latest[g] = at;
                const auto m = members.find(g);
                if (m == members.end()) return;
                onPath.insert(g);
                for (size_t oi : m->second) {
                    const auto ti = trigByUid_.find(objs[oi].uid);
                    if (ti == trigByUid_.end()) continue;
                    const TrigDef& y0 = trigs_[ti->second];
                    if (!y0.spawn) continue;
                    TrigDef y = y0;
                    if (y.id == 0) { const auto oi2 = objId.find(y.uid); if (oi2 != objId.end()) y.id = oi2->second; }
                    if (y.id == 901 && y.dirDist == 0.0 && !y.mvtgt && !y.lockPlayer && !y.lockCam && !y.lockPX && !y.lockPY && !y.lockCX && !y.lockCY) e.window = std::max(e.window, at + y.dur);

                    else if (y.id == 1049 || y.id == 2899 || visual.count(y.id)) e.window = std::max(e.window, at + ((y.id == 1049 || y.id == 2899) ? 0.0 : y.dur));
                    else if (y.id == 1268 && !y.remap && !y.sordd) { e.window = std::max(e.window, at + y.sdelay); walk(y.target, at + y.sdelay); }
                    else { e.fixed = false; if (!e.why) { e.why = y.id; e.whyUid = y.uid; } }
                }
                onPath.erase(g);
            };
            walk(root.target, 0.0);
            for (const int ev : root.evList) { EvTick& o = r[ev]; if (!e.fixed) { o.fixed = false; if (!o.why) { o.why = e.why; o.whyUid = e.whyUid; } } o.window = std::max(o.window, e.window); }
        }
        return r;
    }

private:
    bool spawnDelayRng_ = false;
    static bool spawnDelayKnown(const TrigDef& t) { return !t.srangeUnknown && (t.srange == 0.f || t.randOk); }
    static bool isTriggerRngDraw(const TrigDef& t) { return t.id == 1912 || t.id == 2068 || (t.id == 1268 && t.srange != 0.f); }
    unsigned drawTriggerR15() {
        rng_ = rng_ * 0x343fdULL + 0x269ec3ULL;
        ++randDraws_;
        return (unsigned)((rng_ >> 16) & 0x7fff);
    }
    using RemapKeys = std::vector<std::pair<int, int>>;
    struct SpawnRemap { RemapKeys groups; int origin = 0; bool operator!=(const SpawnRemap& o) const { return origin != o.origin || groups != o.groups; } };
    struct Cmd {
        size_t trig = 0;
        bool rotate = false;
        uint64_t kfSpawned = 0;
        bool kf = false;
        bool follow = false;
        bool scale = false; double sclX = 1.0, sclY = 1.0, lastE = 0.0;
        double dx = 0, dy = 0, total = 0, dur = 0, rate = 2.0;
        int kind = 0;
        float el = 0.0f;
        bool skip = true, done = false;
        double lastX = 0, lastY = 0, lastR = 0;
        int target = 0, center = 0;
        int uid = 0, id = 0;
        bool lockrot = false;
        bool paused = false;
        int ctrObj = 0; bool ctrCol = false;
        bool lockCX = false, lockCY = false;
    bool lockPX = false, lockPY = false;
        double modX = 1.0, modY = 1.0, time = 0.0;
    };
    SharedConst<std::vector<TrigDef>> trigs_;
    SharedConst<std::map<int, std::vector<size_t>>> chanQ_;
    std::map<int, size_t> chanIdx_;
    std::map<int, bool> chanRev_;
    int activeChan_ = 0;
    bool vertical_ = false;
    bool pyKnown_ = true;
    bool chanModel_ = false;
    std::vector<Cmd> cmds_;
public:
    long long sclMoves = 0; std::set<int> sclMoved;
    double orbDelay = 0.0;
    bool areaScaleFirst = false;
    bool rotReplace = false;
private:
    struct SeqState { int idx = 0; float lastT = -1.0f; bool has = false; };
    std::unordered_map<long long, SeqState> seq_;
public:

    uint64_t rng_ = 0;
    bool drawOnFollow = false;
    std::vector<long long> pendDraw_;
    bool rngPinFirst_ = false;
    long long randDraws_ = 0;
private:
    double levelTime_ = 0.0;
    double warp_ = 1.0;
    float physicsStepDt() const { return (float)((1.0 / kTicksPerSecond) * std::min(warp_, 1.0)); }
    bool touchFed_ = false;
    bool evFed_ = false;

    struct EvListener { int ev = 0, key = 0, target = 0, trigUid = 0; SpawnRemap remap; };
    std::vector<EvListener> evListen_;
    struct GameEvt { int ev = 0, material = 0, player = 0; };
    std::map<long long, std::vector<GameEvt>> evAt_;
    std::set<std::pair<int, int>> evDone_;
    bool gtogFed_ = false;
    std::set<int> gtogTaps_;
    struct GTog { int group; bool on; int uid; };
    std::map<long long, std::vector<GTog>> gtogAt_;
    std::map<long long, std::vector<int>> touchAt_;
    std::map<long long, std::vector<std::pair<int, int>>> itemAt_;
    std::unordered_map<int, int> itemCount_;
    struct CountEntry { bool multi = false, activate = false; int last = 0, target = 0, group = 0, trigUid = 0; };
    std::unordered_map<int, std::vector<CountEntry>> countReg_;
    std::set<int> persistItems_;
    std::set<std::pair<long long, int>> lateAt_;
    bool curLate_ = false;
    bool touchCall_ = false;
    SharedConst<std::unordered_map<int, bool>> multiMap_;
    std::set<int> spawnedOnce_;
    bool recordComplete_ = false;
    bool spawnFedOn_ = false;
    bool spawnFedStops_ = false;
    int spawnFedMode_ = 1;
    std::map<long long, std::vector<int>> spawnAt_;
    SharedConst<std::set<int>> fedSpawn_;
    SharedConst<std::map<int, std::set<std::string>>> fedReason_;
    SharedConst<std::map<int, std::set<std::string>>> fedGroupReasons_;
    SharedConst<std::map<int, std::set<int>>> spawnBlockers_;
    SharedConst<std::set<int>> modelledTargets_;
    SharedConst<std::set<int>> uncoveredObjs_;
    SharedConst<std::set<int>> other_, uncoveredGroups_, otherBase_, modelled_, touchFedGroups_;
    SharedConst<std::unordered_map<int, size_t>> trigByUid_;
    bool anyRemap_ = false;
    SharedConst<std::unordered_map<int, std::vector<int>>> spawnersOf_;
    SharedConst<std::unordered_map<int, std::vector<long long>>> fireSteps_;

    template <class F> void forSpawnRemap(const TrigDef& root, F visit) const {
        std::map<int, std::set<int>> aliases;
        std::set<int> groups;
        std::set<size_t> reached;
        std::vector<int> work;
        auto addGroup = [&](int g) { if (g > 0 && groups.insert(g).second) work.push_back(g); };
        auto addKeys = [&](const RemapKeys& keys) {
            for (const auto& [from, to] : keys)
                if (from > 0 && to > 0 && aliases[from].insert(to).second && groups.count(from)) addGroup(to);
        };
        addKeys(root.remapTo);
        addGroup(root.target);
        while (!work.empty()) {
            const int g = work.back(); work.pop_back();
            const auto ai = aliases.find(g);
            if (ai != aliases.end()) for (int to : ai->second) addGroup(to);
            const auto m = members.find(g);
            if (m == members.end()) continue;
            for (size_t oi : m->second) {
                const auto ti = trigByUid_.find(objs[oi].uid);
                if (ti == trigByUid_.end() || !reached.insert(ti->second).second) continue;
                const TrigDef& t = trigs_[ti->second];
                if (t.id == 1268) { addGroup(t.target); addKeys(t.remapTo); }
            }
        }
        for (size_t i : reached) {
            const TrigDef& t = trigs_[i];
            auto report = [&](int g, bool centre) {
                if (g <= 0 || !aliases.count(g)) return;
                std::set<int> seen{g};
                std::vector<int> todo{g};
                while (!todo.empty()) {
                    const int from = todo.back(); todo.pop_back();
                    const auto ai = aliases.find(from);
                    if (ai == aliases.end()) continue;
                    for (int to : ai->second) if (seen.insert(to).second) { visit(t, to, centre); todo.push_back(to); }
                }
            };
            report(t.target, false);
            report(t.center, true);
        }
    }
    struct PendingSpawn { int group = 0; int objUid = 0; bool ordered = false; double delay = 0, time = 0; bool done = false; int trigUid = 0; bool paused = false; SpawnRemap remap; };

    struct TimerSt { double time = 0, stop = 0; float mod = 1.0f; bool running = false, ignoreTW = false, stopOn = false, paused = false; int target = 0, trigUid = 0; SpawnRemap remap; uint64_t seq = 0; };
    uint64_t timerSeq_ = 0;
    std::map<int, TimerSt> timers_;
    SharedConst<std::unordered_map<int, std::vector<OrderedSpawnMember>>> orderedSpawnMembers_;
    int curSpawnUid_ = 0;

    SpawnRemap curRemap_;
    static int remappedGroup(int group, const RemapKeys& keys) {
        for (const auto& kv : keys) if (group == kv.first) return kv.second;
        return group;
    }
    static SpawnRemap spawnRemapOf(const TrigDef& t, const SpawnRemap& inherited) {

        if (t.resetRemap == 1 || (t.resetRemap < 0 && t.remapTo.empty()))
            return {t.remapTo, t.remapTo.empty() ? 0 : t.uid};
        if (t.remapTo.empty()) return inherited;

        SpawnRemap result{t.remapTo, inherited.origin ? inherited.origin : t.uid};

        if (t.resetRemap == 0 && !inherited.groups.empty())
            for (auto& kv : result.groups) kv.second = remappedGroup(kv.second, inherited.groups);
        result.groups.insert(result.groups.end(), inherited.groups.begin(), inherited.groups.end());
        return result;
    }
    static void applyRemapKeys(TrigDef& x, const RemapKeys& keys, bool remapMainObj) {
        const int ga0 = x.tmodctr > 0 ? x.tmodctr : x.target, center0 = x.center;
        x.target = remappedGroup(x.target, keys);
        x.center = remappedGroup(x.center, keys);
        x.tmodctr = remappedGroup(x.tmodctr, keys);
        if (remapMainObj) {
            if ((x.tmodctr > 0 ? x.tmodctr : x.target) != ga0) x.mvaCol = false;
            if (x.center != center0) x.ctrCol = false;
        }
    }
    double curOvershoot_ = 0.0;

    std::vector<PendingSpawn> pending_;
    size_t pendLen_ = 0;
    void pendPush(const PendingSpawn& p) { if (pendLen_ < pending_.size()) pending_[pendLen_] = p; else pending_.push_back(p); ++pendLen_; }
    int spawnDepth_ = 0;
    enum class SpawnPhase { Body, Head, NextHead };
    struct SpawnPhaseScope {
        SpawnPhase& phase;
        SpawnPhase saved;
        SpawnPhaseScope(SpawnPhase& at, SpawnPhase now) : phase(at), saved(at) { phase = now; }
        ~SpawnPhaseScope() { phase = saved; }
    };
    using SpawnKey = std::array<int, 3>;
    struct SpawnTick { std::set<SpawnKey> head, body; int duplicates = 0; bool operator!=(const SpawnTick& o) const { return duplicates != o.duplicates || head != o.head || body != o.body; } };
    SpawnTick spawnedStep_, spawnedNext_;
    SpawnPhase spawnDedupePhase_ = SpawnPhase::Body;
    bool spawnLoopHalted_ = false;
    static void addSpawnRemapHash(Hash2& h, const SpawnRemap& remap) {
        if (remap.origin) h.add(0x100000000ULL | (uint32_t)remap.origin);
        h.add((uint64_t)remap.groups.size());
        for (const auto& [from, to] : remap.groups) h.add(((uint64_t)(uint32_t)from << 32) | (uint32_t)to);
    }
    bool haveSpawnDedupeState() const {
        return spawnLoopHalted_ || !spawnedStep_.head.empty() || !spawnedStep_.body.empty() || !spawnedNext_.head.empty();
    }
    Hash2 spawnDedupeHash() const {
        Hash2 h;
        h.add(spawnLoopHalted_);
        for (const SpawnTick* tick : {&spawnedStep_, &spawnedNext_}) {
            h.add((uint64_t)tick->duplicates);
            for (const auto* phase : {&tick->head, &tick->body}) {
                h.add((uint64_t)phase->size());
                for (const auto& k : *phase) {
                    h.add(((uint64_t)(uint32_t)k[0] << 32) | (uint32_t)k[1]);
                    h.add((uint64_t)(uint32_t)k[2]);
                }
            }
        }
        return h;
    }
    std::unordered_map<int, AreaDef> areaDefs_;
    SharedConst<std::unordered_map<int, AreaDef>> areaOrig_;
    SharedConst<std::unordered_map<int, int>> uncoveredObjBy_;
    SharedConst<std::vector<std::pair<int, int>>> uncoveredAreas_;
    std::unordered_map<int, AreaEdit> areaEdits_;
    struct AreaTrans { float start = 0, end = 0, dur = 0, el = 0, rate = 2; int type = 0, buf = -1; };
    std::unordered_map<int, std::map<int, AreaTrans>> areaTrans_;
    static double* areaSlot(AreaDef& a, int idx) {
        switch (idx) { case 0: return &a.len; case 2: return &a.off; case 6: return &a.deadzone; case 11: return &a.moveX; case 13: return &a.moveY;
                       case 7: return &a.moveDist; case 15: return &a.scaleX; case 17: return &a.scaleY; case 25: return &a.offY; case 27: return &a.relFade;
                       case 21: case 22: case 23: case 24: { static thread_local double sink = 0.0; return &sink; } }
        return nullptr;
    }

    void updateTransitions(int uid) {
        const auto ti = areaTrans_.find(uid);
        if (ti == areaTrans_.end()) return;
        AreaDef& a = areaDefs_[uid];
        const float dt = physicsStepDt();
        for (auto it = ti->second.begin(); it != ti->second.end();) {
            AreaTrans& tr = it->second;
            tr.el = dt + tr.el;
            double* slot = areaSlot(a, it->first);
            if (tr.el < tr.dur) {
                float f = tr.el / tr.dur;
                if (tr.buf != -1) {
                    if (tr.buf == -2) f = eased(f, tr.type, tr.rate);
                    else {
                        const int k = (int)(f * 100.0f);
                        const float lo = eased((float)k / 100.0f, tr.type, tr.rate), hi = eased((float)(k + 1) / 100.0f, tr.type, tr.rate);
                        f = (f - (float)k * 0.01f) * (hi - lo) * 100.0f + lo;
                    }
                }
                if (slot) *slot = (double)((tr.end - tr.start) * f + tr.start);
                ++it;
            } else {
                if (slot) *slot = (double)tr.end;
                it = ti->second.erase(it);
            }
        }
    }

    void fireAreaEdit(const TrigDef& t) {
        const auto ei = areaEdits_.find(t.uid);
        if (ei == areaEdits_.end()) return;
        const AreaEdit& e = ei->second;
        std::vector<int> hit;
        if (e.useEffect) {
            for (int di : areaInsts_) {
                const auto fx = areaFx_.find(di);
                if (fx != areaFx_.end() && fx->second == e.target) { hit.push_back(di); if (e.target > 0) break; }
            }
        } else {
            const auto gm = members.find(e.target);
            if (gm != members.end())
                for (size_t oi : gm->second)
                    for (int di : areaInsts_) if (di == objs[oi].uid) hit.push_back(di);
        }
        for (int di : hit) {
            AreaDef& a = areaDefs_[di];
            for (const auto& fv : e.fields) {
                double* slot = areaSlot(a, fv.first);
                if (!slot) continue;
                if (e.dur > 0.0f) {
                    AreaTrans tr;
                    tr.start = (float)*slot; tr.end = fv.second; tr.dur = e.dur; tr.rate = e.rate; tr.type = e.type; tr.buf = e.buf;
                    areaTrans_[di][fv.first] = tr;
                } else *slot = (double)fv.second;
            }
        }
    }
    double curPx_ = 0, curPy_ = 0;
    double prev2Px_ = 0, prev2Py_ = 0;
    bool havePrev2_ = false, havePrevAny_ = false;
    double prevPx_ = 0, prevPy_ = 0;
    bool havePrev_ = false;
    Cam prevCam_, prev2Cam_;
    long long curTick_ = 0;
    SharedConst<std::unordered_map<int, std::vector<int>>> areaArrays_;
    SharedConst<std::unordered_map<int, std::unordered_map<int, std::vector<int>>>> areaDicts_;
    long long areaStep_ = 0;
    std::vector<size_t> areaTouchedPrev_, areaTouchedCur_;
    std::map<long long, double> crossRef_;
    SharedConst<std::unordered_map<int, std::pair<int, bool>>> areaEditInfo_;
    SharedConst<std::unordered_map<int, int>> areaFx_;
    std::vector<int> areaInsts_;

    static float areaEaseWith(int buf, int type, double rate, float u) {
        if (buf == -1) return u;
        if (buf == -2) return eased(u, type, (float)rate);
        const int k = (int)(u * 100.0f);
        if (k >= 100) return eased(1.0f, type, (float)rate);
        const float lo = eased((float)k / 100.0f, type, (float)rate), hi = eased((float)(k + 1) / 100.0f, type, (float)rate);
        return (u - (float)k * 0.01f) * (hi - lo) * 100.0f + lo;
    }
    static float areaEase(const AreaDef& a, float u) { return areaEaseWith(a.eInBuf, a.eInType, a.eInRate, u); }

    struct AreaEO { int step = 0; CowPages<int, 9> stamp; };
    std::unordered_map<int, AreaEO> areaEO_;
    bool areaMoveOf(const AreaDef& a, float c, float cRaw, double ox, double oy, size_t objIdx, float& dx, float& dy) {
        setVarObj(objIdx);
        const float pos = (float)(a.dirType == 2 ? oy : ox);
        const float u = areaU(a, ox, oy, c);
        if (a.eOutOn) {
            AreaEO& eo = areaEO_[a.uid];
            if (eo.stamp.size() != objs.size()) eo.stamp.assign(objs.size(), 0);
            if (!(u < 1.0f)) { if (eo.stamp[objIdx] != 0) eo.stamp.mut(objIdx) = 0; return false; }

            int side = (pos >= cRaw) ? 1 : 0;
            if (u > 0.01f && u < 0.99f) {
                int& st = eo.stamp.mut(objIdx);
                const int s = eo.step;
                if (st == s - 2) { side = 0; st = s; }
                else { int v = side; if (st == s - 1) v = 1; side = v; st = v + s; }
            }
            const float e = side == 0 ? areaEaseWith(a.eOutBuf, a.eOutType, a.eOutRate, u) : areaEase(a, u);
            return areaDispAt(a, e, ox, oy, dx, dy);
        }
        if (!(u < 1.0f)) return false;
        return areaDispAt(a, areaEase(a, u), ox, oy, dx, dy);
    }

    std::shared_ptr<const std::vector<float>> varTab_;
    std::shared_ptr<const std::vector<int>> varIdx_;
    int arVi_ = 0;
public:
    bool varKnown() const { return varTab_ != nullptr && varIdx_ != nullptr; }
    void setVariance(std::vector<float> tab, const std::unordered_map<int, int>& idxOfUid) {
        auto vi = std::make_shared<std::vector<int>>(objs.size(), 0);
        for (const auto& kv : idxOfUid) { const auto it = byUid.find(kv.first); if (it != byUid.end()) (*vi)[it->second] = kv.second; }
        varTab_ = std::make_shared<const std::vector<float>>(std::move(tab));
        varIdx_ = std::move(vi);
    }
private:
    float vAt(int k) const { const int i = arVi_ + k; return (varTab_ && i >= 0 && (size_t)i < varTab_->size()) ? (*varTab_)[(size_t)i] : 0.0f; }
    void setVarObj(size_t i) { arVi_ = (varIdx_ && i < varIdx_->size()) ? (*varIdx_)[i] : 0; }

    float areaValue(const AreaDef& a, float pos, float c) const {
        const float s0 = a.offV == 0 ? pos - c : (pos - c) + (float)a.offV * vAt(1);
        const float s = s0 * (s0 < 0.0f ? (float)a.modFront : (float)a.modBack);
        const float x = s / (float)areaLen(a);
        const float dz = (float)a.deadzone;
        float r = dz == 0.0f ? x : (x - dz) / (1.0f - dz);
        r = r > 1.0f ? 1.0f : (r < 0.0f ? 0.0f : r);
        return a.inbound ? 1.0f - r : r;
    }

    int areaLen(const AreaDef& a) const { return a.lenV == 0 ? (int)a.len : (int)((float)a.lenV * vAt(0) + (float)a.len); }

    float areaTail(const AreaDef& a, float s) const {
        const float x = s / (float)areaLen(a);
        const float dz = (float)a.deadzone;
        float r = dz == 0.0f ? x : (x - dz) / (1.0f - dz);
        r = r > 1.0f ? 1.0f : (r < 0.0f ? 0.0f : r);
        return a.inbound ? 1.0f - r : r;
    }
    float arCx_ = 0.0f, arCy_ = 0.0f;
    double arPxLast_ = 0.0; long long arPxStep_ = -1;

    float areaU(const AreaDef& a, double ox, double oy, float c) const {
        if (a.dirType != 0) return areaValue(a, (float)(a.dirType == 2 ? oy : ox), c);
        const float tx = a.offV == 0 ? (float)a.off + arCx_ : (float)a.offV * vAt(1) + ((float)a.off + arCx_), ty = a.offYV == 0 ? (float)a.offY + arCy_ : (float)a.offYV * vAt(2) + ((float)a.offY + arCy_);
        const float dx = (float)ox - tx, dy = (float)oy - ty;
        return areaTail(a, std::sqrt(dx * dx + dy * dy));
    }

    bool areaDispAt(const AreaDef& a, float easedU, double ox, double oy, float& dx, float& dy) const {
        if (!(a.dirType == 0 && a.relative && a.angleMode)) return areaMoveDisp(a, easedU, dx, dy);
        const float dist = a.moveDistV == 0 ? (float)a.moveDist : (float)a.moveDistV * vAt(10) + (float)a.moveDist;
        if (dist == 0.0f) return false;
        const float vx = (float)ox - arCx_, vy = (float)oy - arCy_;
        const float len = std::sqrt(vx * vx + vy * vy);
        float f = (1.0f - easedU) * dist;
        const float fade = std::max(0.0f, (float)a.relFade);
        if (len < fade) f = (1.0f - easedU) * (dist * len * (1.0f / fade));
        if (!(len > 0.0f)) { dx = 0.0f; dy = 0.0f; return true; }
        dy = f * (vy / len); dx = f * (vx / len);
        return true;
    }

    bool blindAny_ = false;
    bool blindSticky_ = false;
    std::vector<size_t> areaBlind_;
    void setBlind(size_t i) { blindSticky_ = true; if (!objs[i].blind || objs[i].blindArea) { ObjState& o = objs.mut(i); o.blind = true; o.blindArea = false; blindAny_ = true; } }

    static bool areaStateless(const AreaDef& a) { return a.dirType == 1 && a.inbound && a.twoDir && !a.eOutOn && !a.scaleKind && a.index < 1; }
    void setBlindArea(size_t i) { if (!objs[i].blind) { ObjState& o = objs.mut(i); o.blind = true; o.blindArea = true; areaBlind_.push_back(i); blindAny_ = true; } }
public:
    bool anyBlind() const { return blindAny_; }

    bool areaReaches(const AreaDef& a, size_t i) const {
        if (a.index < 1) { const auto m = members.find(a.target); return m != members.end() && std::find(m->second.begin(), m->second.end(), i) != m->second.end(); }
        const int uid = objs[i].uid;
        for (int ai : {a.index - 1, a.index}) { const auto ar = areaArrays_.find(ai); if (ar != areaArrays_.end() && std::find(ar->second.begin(), ar->second.end(), uid) != ar->second.end()) return true; }
        const auto dk = areaDicts_.find(a.index + 1);
        if (dk != areaDicts_.end()) for (const auto& pk : dk->second) if (std::find(pk.second.begin(), pk.second.end(), uid) != pk.second.end()) return true;
        return false;
    }

    static bool areaYShapeOk(const AreaDef& a) { return !(a.scaleKind || a.special != -1 || a.dirType != 0 || !a.relative || !a.angleMode || a.anyVar() || a.eOutOn || a.eInBuf == -3 || (int)a.len <= 0 || a.index >= 1); }
    const AreaDef* areaDefPtr(int uid) const { const auto it = areaDefs_.find(uid); return it == areaDefs_.end() ? nullptr : &it->second; }
    const AreaDef* areaYSole(size_t i) const {
        const AreaDef* sole = nullptr; int n = 0;
        for (const auto& kv : areaDefs_) if (areaReaches(kv.second, i)) { ++n; sole = &kv.second; }
        if (n != 1 || !sole || !areaYShapeOk(*sole)) return nullptr;
        return sole;
    }
    bool areaYPieces(size_t i, double& bx, double& by, double& cx) const {
        if (arPxStep_ != curTick_ || i >= objs.size()) return false;
        const ObjState& o = objs[i];
        bx = o.x - (double)o.ax; by = o.y - (double)o.ay; cx = arPxLast_;
        return true;
    }

    bool areaYDisp(const AreaDef& a, float cx, float cy, double ox, double oy, float& dx, float& dy) const {
        const float tx = (float)a.off + cx, ty = (float)a.offY + cy;
        const float ddx = (float)ox - tx, ddy = (float)oy - ty;
        const float u = areaTail(a, std::sqrt(ddx * ddx + ddy * ddy));
        if (!(u < 1.0f)) return false;
        const float e = areaEase(a, u);
        const float dist = (float)a.moveDist;
        if (dist == 0.0f) return false;
        const float vx = (float)ox - cx, vy = (float)oy - cy;
        const float len = std::sqrt(vx * vx + vy * vy);
        float f = (1.0f - e) * dist;
        const float fade = std::max(0.0f, (float)a.relFade);
        if (len < fade) f = (1.0f - e) * (dist * len * (1.0f / fade));
        if (!(len > 0.0f)) { dx = 0.0f; dy = 0.0f; return true; }
        dy = f * (vy / len); dx = f * (vx / len);
        return true;
    }
private:
    void resetArea(size_t i) {
        if (objs[i].areaStamp == areaStep_) return;
        ObjState& o = objs.mut(i);
        o.areaStamp = areaStep_;
        o.x -= (double)o.ax; o.y -= (double)o.ay; o.ax = 0.0f; o.ay = 0.0f; o.asx = 1.0f; o.asy = 1.0f;
        areaTouchedCur_.push_back(i);
    }
    void moveArea(size_t i, float dx, float dy, int trigUid) {
        resetArea(i);
        ObjState& o = objs.mut(i);
        if (dy != 0.0f) { o.ay = dy + o.ay; o.y += (double)dy; }
        if (dx != 0.0f && !o.areaXLock) { o.ax = dx + o.ax; o.x += (double)dx; }
        o.lastTrig = trigUid; o.lastTrigId = 3006;
    }

    bool areaScaleOf(const AreaDef& a, float c, double ox, double oy, float& fx, float& fy, size_t objIdx = (size_t)-1) {
        setVarObj(objIdx);
        const float u = areaU(a, ox, oy, c);
        if (!(u < 1.0f)) return false;
        const float sx = (float)a.scaleX, sy = (float)a.scaleY;
        if (sx == 0.0f && sy == 0.0f) return false;
        const float e = areaEase(a, u);
        fx = (sx - 1.0f) * (1.0f - e) + 1.0f; fy = (sy - 1.0f) * (1.0f - e) + 1.0f;
        return true;
    }
    void scaleArea(size_t i, float fx, float fy, int trigUid) {
        resetArea(i);
        ObjState& o = objs.mut(i);
        o.asx = o.asx * fx; o.asy = o.asy * fy;
        o.lastTrig = trigUid; o.lastTrigId = 3008;
    }

    void areaRange(const AreaDef& a, float c, int& lo, int& hi) const {
        const float kSec = 0.01f;
        const float mF = (float)a.modFront, mB = (float)a.modBack;
        const float m = std::fabs(mB) <= std::fabs(mF) ? mB : mF;
        const float R = (1.0f / std::fabs(m)) * (float)(int)(a.lenV == 0 && a.offV == 0 ? (float)a.len + (float)a.off : (((float)a.lenV + (float)a.len) + (float)a.off) + (float)a.offV);
        auto sec = [&](float v) -> int { return v > 0.0f ? (int)(v < 1e7f ? v * kSec : kSec * 1e7f) : 0; };
        const int lower = sec(c - R), upper = sec(c + R), big = (int)(kSec * 1e7f);
        if (!a.inbound) { lo = a.twoDir ? lower : 0; hi = upper; }
        else { lo = a.twoDir ? 0 : lower; hi = big; }
    }

    bool areaMoveDisp(const AreaDef& a, float easedU, float& dx, float& dy) const {
        const float k = 1.0f - easedU;
        if (a.angleMode) {

            const float dist = a.moveDistV == 0 ? (float)a.moveDist : (float)a.moveDistV * vAt(10) + (float)a.moveDist;
            if (dist == 0.0f) return false;
            const float f = k * dist;
            if (a.angleV != 0) {
                const float ang = vAt(11) * (float)a.angleV + (float)a.angle;
                const float rad = (ang - 90.0f) * 0.017453292f;
                dx = f * std::cos(rad); dy = f * std::sin(rad); return true;
            }
            if (a.angle == 0.0) { dx = f * 0.0f; dy = f * -1.0f; return true; }

            const float rad = (float)((a.angle - 90.0) * 0.017453292519943295);
            dx = f * std::cos(rad); dy = f * std::sin(rad);
            return true;
        }
        const float mx = a.moveXV == 0 ? (float)a.moveX : vAt(8) * (float)a.moveXV + (float)a.moveX, my = a.moveYV == 0 ? (float)a.moveY : vAt(9) * (float)a.moveYV + (float)a.moveY;
        if (mx == 0.0f && my == 0.0f) return false;
        dx = k * mx; dy = k * my;
        return true;
    }
    void stepAreas(double px, double py) {
        arPxLast_ = px; arPxStep_ = curTick_;
        if (prevCam_.ok && !areaBlind_.empty()) {
            for (size_t i : areaBlind_) if (objs[i].blindArea) { ObjState& o = objs.mut(i); o.blind = false; o.blindArea = false; }
            areaBlind_.clear(); blindAny_ = blindSticky_;
        }
        if (areaInsts_.empty() && areaTouchedPrev_.empty()) return;
        ++areaStep_;
        struct EndOfStep {
            TrigShadow& s;
            ~EndOfStep() {
                for (size_t i : s.areaTouchedPrev_) {
                    if (s.objs[i].areaStamp == s.areaStep_) continue;
                    ObjState& o = s.objs.mut(i);
                    o.x -= (double)o.ax; o.y -= (double)o.ay; o.ax = 0.0f; o.ay = 0.0f; o.asx = 1.0f; o.asy = 1.0f;
                }
                s.areaTouchedPrev_.swap(s.areaTouchedCur_);
                s.areaTouchedCur_.clear();
            }
        } endOfStep{*this};
        std::vector<int> order = areaInsts_;
        if (areaScaleFirst) std::stable_sort(order.begin(), order.end(), [&](int a, int b) { const auto ia = areaDefs_.find(a), ib = areaDefs_.find(b); return (ia != areaDefs_.end() && ia->second.scaleKind) && !(ib != areaDefs_.end() && ib->second.scaleKind); });
        for (int di : order) {
            updateTransitions(di);
            const AreaDef& a = areaDefs_[di];
            if (a.eOutOn) areaEO_[di].step += 2;
            float cx = (float)px, cy = (float)py;
            if (a.special <= -3) {
                if (!prevCam_.ok) {
                    if (a.index < 1) { const auto bm = members.find(a.target); if (bm != members.end()) { if (areaStateless(a)) for (size_t i : bm->second) setBlindArea(i); else for (size_t i : bm->second) setBlind(i); } }
                    else {
                        const auto pl = areaArrays_.find(a.index - 1);
                        if (pl != areaArrays_.end()) for (int uid : pl->second) { const auto bi = byUid.find(uid); if (bi != byUid.end()) setBlind(bi->second); }

                        const auto pa = areaArrays_.find(a.index);
                        const auto kd = areaDicts_.find(a.index + 1);
                        if (pa != areaArrays_.end() && kd != areaDicts_.end())
                            for (int uid : pa->second) {
                                const auto ks = kd->second.find(uid);
                                if (ks == kd->second.end()) continue;
                                for (int kid : ks->second) { const auto ki = byUid.find(kid); if (ki != byUid.end()) setBlind(ki->second); }
                            }
                    }
                    continue;
                }
                const int s = -a.special;
                const double fx = s == 3 ? 0.5 : (s <= 6 ? 0.0 : (s <= 8 ? 0.5 : 1.0));
                const double fy = s == 3 || s == 5 || s == 10 ? 0.5 : (s == 4 || s == 7 || s == 9 ? 0.0 : 1.0);
                cx = (float)prevCam_.l + (float)fx * (float)prevCam_.w; cy = (float)prevCam_.b + (float)fy * (float)prevCam_.h;
            } else if (a.special == 0) {
                const auto cm = members.find(a.center);
                if (cm == members.end() || cm->second.empty()) continue;
                resetArea(cm->second.front());
                const ObjState& c = objs[cm->second.front()];
                cx = (float)c.x; cy = (float)c.y;
            }
            arCx_ = cx; arCy_ = cy;
            const float c = (a.dirType == 2 ? cy : cx) + (float)a.off;
            float dx = 0, dy = 0;
            int secLo = 0, secHi = 1 << 30;
            if (a.dirType == 1 && sectionWindow) areaRange(a, (a.dirType == 2 ? cy : cx), secLo, secHi);

            auto inRange = [&](size_t i) {
                const ObjState& o = objs[i];
                if (o.areaAlways) return true;
                const double xx = o.x;
                const int sx = xx > 0.0 ? (int)(xx < 10000000.0 ? (double)0.01f * xx : (double)(0.01f * 1e7f)) : 0;
                return sx >= secLo && sx <= secHi;
            };
            if (a.index < 1) {
                const auto m = members.find(a.target);
                if (m == members.end()) continue;
                for (size_t i : m->second) {
                    if (!inRange(i)) continue;
                    resetArea(i);
                    if (a.scaleKind) { float fx = 1, fy = 1; if (areaScaleOf(a, c, objs[i].x, objs[i].y, fx, fy, i)) scaleArea(i, fx, fy, a.uid); continue; }
                    if (areaMoveOf(a, c, a.dirType == 2 ? cy : cx, objs[i].x, objs[i].y, i, dx, dy)) moveArea(i, dx, dy, a.uid);
                }
            } else {
                const auto pl = areaArrays_.find(a.index - 1);
                const auto pa = areaArrays_.find(a.index);
                const auto kd = areaDicts_.find(a.index + 1);
                if (pl == areaArrays_.end() || pa == areaArrays_.end() || kd == areaDicts_.end()) continue;
                for (int uid : pl->second) {
                    const auto bi = byUid.find(uid);
                    if (bi == byUid.end() || !inRange(bi->second)) continue;
                    resetArea(bi->second);
                    if (a.scaleKind) { float fx = 1, fy = 1; if (areaScaleOf(a, c, objs[bi->second].x, objs[bi->second].y, fx, fy, bi->second)) scaleArea(bi->second, fx, fy, a.uid); continue; }
                    if (areaMoveOf(a, c, a.dirType == 2 ? cy : cx, objs[bi->second].x, objs[bi->second].y, bi->second, dx, dy)) moveArea(bi->second, dx, dy, a.uid);
                }
                for (int uid : pa->second) {
                    const auto bi = byUid.find(uid);
                    if (bi == byUid.end() || !inRange(bi->second)) continue;
                    resetArea(bi->second);
                    if (!areaMoveOf(a, c, a.dirType == 2 ? cy : cx, objs[bi->second].x, objs[bi->second].y, bi->second, dx, dy)) continue;
                    const auto ks = kd->second.find(uid);
                    if (ks == kd->second.end()) continue;
                    for (int kid : ks->second) {
                        const auto ki = byUid.find(kid);
                        if (ki != byUid.end() && !objs[ki->second].areaKidSkip) moveArea(ki->second, dx, dy, a.uid);
                    }
                }
            }
        }
    }
    static bool ignorable(int id) {
        static const int extra = [] { const char* e = std::getenv("TSIGNORE_ID"); return e ? std::atoi(e) : -1; }();

        const bool shader = (id >= 2904 && id <= 2924) && id != 2906 && id != 2908 && id != 2918;
        return id == 1006 || id == 1007 || id == 1585 || id == 3009 || id == 3010 || id == 3014 || id == 3015 || shader || id == extra || (g_shadowParticle && id == 3608);
    }

    static double share(const Cmd& c, double total) {
        const double d = std::max(c.dur, 1.1920928955078125e-07);
        const double ratio = std::min(std::max((double)c.el / d, 0.0), 1.0);
        const float f = eased((float)ratio, c.kind, (float)c.rate);
        const float s = (float)total - (1.0f - f) * (float)total;
        return (double)s;
    }

    static double camCenterX(const Cam& c) { return c.l + c.w * 0.5; }
    static double camCenterY(const Cam& c) { return c.b + c.h * 0.5; }
    struct MoveNode { double dx = 0, dy = 0; bool locked = false, used = false; int uid = 0, id = 0; };
    std::map<int, MoveNode> moveNodes_;
    void stepCommands() {
        moveNodes_.clear();

        struct Led { const Cmd* c; size_t lead; double x, y; };
        std::vector<Led> follows;

        for (const Cmd& c : cmds_) {
            size_t li = 0;
            if (!c.follow || c.done || c.paused || !centreIndex(c.center, c.ctrCol, c.ctrObj, li)) continue;
            const auto node = std::find_if(follows.begin(), follows.end(), [&c](const Led& f) { return f.c->target == c.target && f.c->center == c.center; });
            if (node == follows.end()) follows.push_back({&c, li, objs[li].x, objs[li].y});
            else *node = {&c, li, objs[li].x, objs[li].y};
        }
        std::vector<std::pair<const Cmd*, double>> rots;
        std::vector<std::pair<Cmd*, double>> scales;
        struct KfLater { int group; double delay; int uid; };
        std::vector<KfLater> kfLater;
        for (Cmd& c : cmds_) {
            if (c.done || c.paused) continue;
            const float dtf = physicsStepDt();
            c.time += (double)dtf;
            if (c.skip) c.skip = false;
            else c.el = c.el + dtf;
            if (c.follow) {
                if (c.dur != -1.0 && (double)c.el > 0.0 && (double)c.el >= c.dur) c.done = true;
                continue;
            }
            if (c.kf) {
                double X = 0.0, Y = 0.0;
                const auto kt = g_kfTable.find(c.uid);
                std::vector<std::pair<int, double>> kfFired;
                if (kt != g_kfTable.end() && (size_t)c.kind < kt->second.size()) kt->second[(size_t)c.kind].eval(c.time, X, Y, &c.kfSpawned, &kfFired);
                const double mx = (double)(float)(X - c.lastX), my = (double)(float)(Y - c.lastY);
                c.lastX = X; c.lastY = Y;
                MoveNode& n = moveNodes_[c.target];
                n.dx += mx; n.dy += my;
                if (mx != 0.0 || my != 0.0) { n.uid = c.uid; n.id = c.id; }
                if (c.time >= c.dur) c.done = true;
                for (const auto& sp : kfFired) kfLater.push_back({sp.first, sp.second, c.uid});
                continue;
            }
            if (c.scale) {
                scales.push_back({&c, share(c, 1.0)});
            } else if (!c.rotate) {
                const double sx = share(c, c.dx), sy = share(c, c.dy);
                double mx = sx - c.lastX, my = sy - c.lastY;
                c.lastX = sx; c.lastY = sy;
                const bool locked = c.lockPX || c.lockPY || c.lockCX || c.lockCY;
                if (locked) {
                    if (c.lockPX) mx = havePrev2_ ? (double)((float)prevPx_ - (float)prev2Px_) * c.modX : 0.0;
                    else if (c.lockCX) mx = (prevCam_.ok && prev2Cam_.ok) ? (double)(float)(camCenterX(prevCam_) - camCenterX(prev2Cam_)) * c.modX : 0.0;
                    if (c.lockPY) {
                        float d = havePrev2_ ? (float)prevPy_ - (float)prev2Py_ : 0.0f;
                        if (std::fabs(d) > 4.0f) d = 0.0f;
                        my = (double)d * c.modY;
                    }
                    if ((c.lockCX && !(prevCam_.ok && prev2Cam_.ok)) || (c.lockCY && !(prevCam_.okY && prev2Cam_.okY))) {
                        camLockBlind = true;
                        const auto bm = members.find(c.target);
                        if (bm != members.end()) for (size_t i : bm->second) setBlind(i);
                    }
                    if (!c.lockPY && c.lockCY) my =(prevCam_.okY && prev2Cam_.okY) ? (double)(float)(camCenterY(prevCam_) - camCenterY(prev2Cam_)) * c.modY : 0.0;
                    { static const int perturb = [] { const char* e = std::getenv("TSCAM_PERTURB"); return e ? std::atoi(e) : 0; }();
                      if (perturb == 1 && c.lockCY && !c.lockPY) my = 0.0;
                      if (perturb == 2 && c.lockCX && !c.lockPX) mx = (cam.ok && prevCam_.ok) ? (double)(float)(camCenterX(cam) - camCenterX(prevCam_)) * c.modX : 0.0;
                      if (perturb == 3 && c.lockCX && !c.lockPX) mx = (prevCam_.ok && prev2Cam_.ok) ? (double)(float)(prevCam_.l - prev2Cam_.l) * c.modX : 0.0; }
                    mx = (double)(float)mx; my = (double)(float)my;
                    static const char* const envTsLock = std::getenv("TSLOCK");
                    if (const char* ld = envTsLock) { static int shownL = 0; if (c.uid == std::atoi(ld) && shownL < 100000) { ++shownL; std::printf("tslock: cmd uid %d step %lld px %.6f prevPx %.6f prev2Px %.6f have2 %d mx %.6f my %.6f time %.6f el %.6f\n", c.uid, stepNo_, curPx_, prevPx_, prev2Px_, havePrev2_ ? 1 : 0, mx, my, c.time, c.el); } }
                }
                MoveNode& n = moveNodes_[c.target];
                n.dx += mx; n.dy += my; n.locked = n.locked || locked;
                if (mx != 0.0 || my != 0.0) { n.uid = c.uid; n.id = c.id; }
                if (locked && !(c.dx != 0.0 || c.dy != 0.0)) {
                    if (c.dur <= c.time && c.dur != -1.0) c.done = true;
                    continue;
                }
            } else {
                const double s = share(c, c.total);
                const double dth = s - c.lastR;
                c.lastR = s;
                if (dth != 0.0) rots.push_back({&c, dth});
            }
            if ((double)c.el > 0.0 && (double)c.el >= c.dur) c.done = true;
        }

        std::vector<char> taken(rots.size(), 0);
        for (size_t k = 0; k < rots.size(); ++k) {
            if (taken[k]) continue;
            taken[k] = 1;
            const Cmd& c0 = *rots[k].first;
            float f4 = (float)rots[k].second, f8 = c0.lockrot ? 0.0f : f4;
            for (size_t j = k + 1; j < rots.size(); ++j) {
                if (taken[j]) continue;
                const Cmd& cj = *rots[j].first;
                if (cj.target != c0.target || cj.center != c0.center) continue;
                taken[j] = 1;
                const float d = (float)rots[j].second;
                f4 = d + f4;
                if (!cj.lockrot) f8 = d + f8;
            }
            rotateGroup(c0, (double)f4, (double)f8);
        }
        for (auto& sc : scales) { scaleGroup(*sc.first, sc.second); sc.first->lastE = sc.second; }
        for (auto& kv : moveNodes_) {
            MoveNode& n = kv.second;
            if (n.used) continue;
            const double mx = (double)(float)n.dx, my = (double)(float)n.dy;
            if (mx == 0.0 && my == 0.0) continue;
            const auto it = members.find(kv.first);
            if (it == members.end()) continue;
            for (size_t i : it->second) {
                ObjState& o = objs.mut(i);
                if (o.areaXLock) o.x += 0.0; else o.x += mx;
                o.y += my;
                o.lastTrig = n.uid; o.lastTrigId = n.id;
            }
        }
        for (const Led& f : follows) {
            const auto it = members.find(f.c->target);
            if (it == members.end()) continue;
            if (objs[f.lead].blind) for (size_t i : it->second) setBlind(i);
            const double dx = (objs[f.lead].x - f.x) * f.c->modX, dy = (objs[f.lead].y - f.y) * f.c->modY;
            if (dx == 0.0 && dy == 0.0) continue;
            for (size_t i : it->second) {
                ObjState& o = objs.mut(i);
                if (!o.areaXLock) o.x += dx;
                o.y += dy;
                o.lastTrig = f.c->uid; o.lastTrigId = f.c->id;
            }
        }
        for (const KfLater& sp : kfLater) {
            const int keepSp = curSpawnUid_; const SpawnRemap keepR = curRemap_;
            curSpawnUid_ = sp.uid; curRemap_ = {};
            if (!(sp.delay > 0.0)) spawnGroup(sp.group, false, 0.0);
            else { PendingSpawn pd; pd.group = sp.group; pd.ordered = false; pd.delay = sp.delay; pd.trigUid = sp.uid; pendPush(pd); }
            curRemap_ = keepR; curSpawnUid_ = keepSp;
        }
        { static const int kfPosUid = [] { const char* e = std::getenv("KFPOS"); return e ? std::atoi(e) : 0; }();
          if (kfPosUid > 0) { const auto bi = byUid.find(kfPosUid); if (bi != byUid.end()) std::printf("kfpos: step %lld uid %d x %.4f y %.4f cmds %zu\n", stepNo_, kfPosUid, objs[bi->second].x, objs[bi->second].y, cmds_.size()); } }
        cmds_.erase(std::remove_if(cmds_.begin(), cmds_.end(), [](const Cmd& c) { return c.done; }), cmds_.end());
    }

    bool centreIndex(int group, bool ctrCol, int ctrObj, size_t& ci) const {
        if (ctrCol) { if (ctrObj > 0) { const auto bi = byUid.find(ctrObj); if (bi != byUid.end()) { ci = bi->second; return true; } } return false; }
        const auto ct = group ? members.find(group) : members.end();
        if (ct != members.end() && !ct->second.empty()) { ci = ct->second.front(); return true; }
        return false;
    }

    void rotateGroup(const Cmd& c, double dthDeg, double ownDeg) {
        const auto it = members.find(c.target);
        if (it == members.end()) return;

        size_t ci = 0; bool haveCentre = false;
        if (c.ctrCol) {
            if (c.ctrObj > 0) { const auto bi = byUid.find(c.ctrObj); if (bi != byUid.end()) { ci = bi->second; haveCentre = true; } }
        } else {
            const auto ct = c.center ? members.find(c.center) : members.end();
            if (ct != members.end() && !ct->second.empty()) { ci = ct->second.front(); haveCentre = true; }
        }
        if (!haveCentre) {
            for (size_t i : it->second) {
                ObjState& o = objs.mut(i);
                if (ownDeg != 0.0 && !o.noOwnRot) o.rot += ownDeg;
                o.lastTrig = c.uid; o.lastTrigId = c.id;
            }
            return;
        }
        if (objs[ci].blind) for (size_t i : it->second) setBlind(i);
        if (floatRotate) {

            const float th = (float)dthDeg;
            const float rad = -(th * 0.01745329252f);
            const float cs = std::cos(rad), sn = std::sin(rad);
            const ObjState& C = objs[ci];
            const auto cb = boxOffsetOf(ci);
            const float cox = (float)((C.x - (double)C.ax) - cb.first), coy = (float)((C.y - (double)C.ay) - cb.second);
            float mvx = 0.0f, mvy = 0.0f;
            {
                const auto nd = moveNodes_.find(c.target);
                if (nd != moveNodes_.end() && !nd->second.used) { nd->second.used = true; mvx = (float)nd->second.dx; mvy = (float)nd->second.dy; }
            }
            for (size_t i : it->second) {
                ObjState& o = objs.mut(i);
                const auto b = boxOffsetOf(i);
                const float px = (float)(((o.x - (double)o.ax) - b.first) - (double)cox), py = (float)(((o.y - (double)o.ay) - b.second) - (double)coy);
                const float qx = mvx + (float)((double)cs * px + (double)(-sn) * py + (double)cox), qy = mvy + (float)((double)sn * px + (double)cs * py + (double)coy);
                o.x = ((((double)qx + b.first) - o.x) + (double)o.ax) + o.x;
                o.y = ((((double)qy + b.second) - o.y) + (double)o.ay) + o.y;
                if (ownDeg != 0.0 && !o.noOwnRot) o.rot = rotFloat ? (double)((float)o.rot + (float)ownDeg) : o.rot + ownDeg;
                o.lastTrig = c.uid; o.lastTrigId = c.id;
            }
            return;
        }
        const double a = dthDeg * 3.14159265358979323846 / 180.0;
        const double ca = std::cos(a), sa = std::sin(a);
        const auto cb = boxOffsetOf(ci);
        const double cxp = objs[ci].x - cb.first, cyp = objs[ci].y - cb.second;
        for (size_t i : it->second) {
            ObjState& o = objs.mut(i);
            if (i != ci || c.center) {
                const auto b = boxOffsetOf(i);
                const double ox = (o.x - b.first) - cxp, oy = (o.y - b.second) - cyp;
                if (i != ci) { o.x = (cxp + ox * ca + oy * sa) + b.first; o.y = (cyp - ox * sa + oy * ca) + b.second; }
            }
            if (ownDeg != 0.0 && !o.noOwnRot) o.rot += ownDeg;
            o.lastTrig = c.uid; o.lastTrigId = c.id;
        }
    }

    void scaleGroup(const Cmd& c, double e) {
        const auto it = members.find(c.target);
        if (it == members.end()) return;
        size_t ci = 0; bool haveCentre = false;
        if (c.ctrCol) {
            if (c.ctrObj > 0) { const auto bi = byUid.find(c.ctrObj); if (bi != byUid.end()) { ci = bi->second; haveCentre = true; } }
        } else {
            const auto ct = c.center ? members.find(c.center) : members.end();
            if (ct != members.end() && !ct->second.empty()) { ci = ct->second.front(); haveCentre = true; }
        }
        auto held = [](double s) { return (std::fabs(s) <= 0.01 && std::fabs(s) != 0.01) ? (s < 0.0 ? -0.01 : 0.01) : s; };
        const double curX = held((c.sclX - 1.0) * e + 1.0), curY = held((c.sclY - 1.0) * e + 1.0);
        const double prvX = held((c.sclX - 1.0) * c.lastE + 1.0), prvY = held((c.sclY - 1.0) * c.lastE + 1.0);
        const float ax = (float)curX * (float)(1.0 / prvX), ay = (float)curY * (float)(1.0 / prvY);
        if (!haveCentre) {
            for (size_t i : it->second) {
                ObjState& o = objs.mut(i);
                o.osx *= ax; o.osy *= ay;
                o.lastTrig = c.uid; o.lastTrigId = c.id;
            }
            return;
        }
        if (objs[ci].blind) for (size_t i : it->second) setBlind(i);
        const ObjState& C = objs[ci];
        const auto cb = boxOffsetOf(ci);
        const float cox = (float)((C.x - (double)C.ax) - cb.first), coy = (float)((C.y - (double)C.ay) - cb.second);
        float mvx = 0.0f, mvy = 0.0f;
        {
            const auto nd = moveNodes_.find(c.target);
            if (nd != moveNodes_.end() && !nd->second.used) { nd->second.used = true; mvx = (float)nd->second.dx; mvy = (float)nd->second.dy; }
        }
        for (size_t i : it->second) {
            ObjState& o = objs.mut(i);
            const auto b = boxOffsetOf(i);
            const float px = (float)(((o.x - (double)o.ax) - b.first) - (double)cox), py = (float)(((o.y - (double)o.ay) - b.second) - (double)coy);
            const float qx = mvx + (float)((double)ax * px + (double)cox), qy = mvy + (float)((double)ay * py + (double)coy);
            const double nx = ((((double)qx + b.first) - o.x) + (double)o.ax) + o.x, ny = ((((double)qy + b.second) - o.y) + (double)o.ay) + o.y;
            if (std::fabs(nx - o.x) > 1e-4 || std::fabs(ny - o.y) > 1e-4) { ++sclMoves; if (g_collectSclMoved) sclMoved.insert(o.uid); }
            o.x = nx; o.y = ny;
            o.osx *= ax; o.osy *= ay;
            o.lastTrig = c.uid; o.lastTrigId = c.id;
        }
    }

    void toggle(int group, bool on, int uid) {
        bool& bit = groupBit.try_emplace(group, true).first->second;
        if (bit == on) return;
        bit = on;
        const auto it = members.find(group);
        if (it == members.end()) return;
        for (size_t i : it->second) { ObjState& o = objs.mut(i); o.counter += on ? 1 : -1; o.lastTrig = uid; o.lastTrigId = 1049; }
    }

    void fireSpawnFed(long long t) {
        if (!spawnFedOn_ && !spawnFedStops_) return;
        const auto it = spawnAt_.find(t);
        if (it == spawnAt_.end()) return;
        for (int uid : it->second) {
            if (!fedSpawn_.count(uid)) continue;
            const auto ti = trigByUid_.find(uid);
            if (ti == trigByUid_.end()) continue;
            const double keep = curOvershoot_;
            curOvershoot_ = 0.0;
            TrigDef x = trigs_[ti->second];
            applySpawnRemap(x, t);
            fire(x);
            curOvershoot_ = keep;
        }
    }

    void applySpawnRemap(TrigDef& x, long long t) {
        if (!anyRemap_) return;
        const auto bi = byUid.find(x.uid);
        if (bi == byUid.end()) return;
        auto sp = spawnersOf_.find(x.uid);
        if (sp == spawnersOf_.end()) {
            std::vector<int> v;
            for (const TrigDef& s : trigs_) {
                if (s.id != 1268) continue;
                const auto m = members.find(s.target);
                if (m != members.end() && std::find(m->second.begin(), m->second.end(), bi->second) != m->second.end()) v.push_back(s.uid);
            }
            sp = spawnersOf_.emplace(x.uid, std::move(v)).first;
        }
        if (fireSteps_.empty()) for (const auto& kv : touchAt_) for (int u : kv.second) fireSteps_.mut()[u].push_back(kv.first);
        int best = 0; long long bestT = -1, bestErr = -1;
        if (sp->second.empty()) {

            if (!nestedRemap) return;
            const auto ci = touchAt_.find(t);
            if (ci == touchAt_.end()) return;
            for (int u : ci->second) {
                const auto si3 = trigByUid_.find(u);
                if (si3 == trigByUid_.end() || trigs_[si3->second].id != 1268 || trigs_[si3->second].remapTo.empty()) continue;
                if (best && trigs_[trigByUid_.find(best)->second].remapTo != trigs_[si3->second].remapTo) return;
                best = u;
            }
            if (!best) return;
            bestT = t;
        }

        if (!best) for (int su : sp->second) {
            const auto fs = fireSteps_.find(su);
            if (fs == fireSteps_.end()) continue;
            const auto up = std::upper_bound(fs->second.begin(), fs->second.end(), t);
            if (up == fs->second.begin()) continue;
            const long long ts = *(up - 1);
            long long delay = 0;
            const auto si2 = trigByUid_.find(su);
            if (spawnDelayRemap && si2 != trigByUid_.end() && trigs_[si2->second].sdelay > 0.0) delay = std::max(0LL, (long long)std::llround(trigs_[si2->second].sdelay * kTicksPerSecond) - 1);
            if (spawnDelayRemap && si2 != trigByUid_.end() && trigs_[si2->second].sordd) {
                double x0 = 1e18;
                const auto gm = members.find(trigs_[si2->second].target);
                if (gm != members.end())
                    for (size_t oi : gm->second) { const auto ti2 = trigByUid_.find(objs[oi].uid); if (ti2 != trigByUid_.end()) x0 = std::min(x0, trigs_[ti2->second].cx); }
                if (x0 < 1e17 && x.cx >= x0) delay += (long long)std::llround((x.cx - x0) / 311.58 * kTicksPerSecond);
            }
            const long long err = spawnDelayRemap ? std::llabs((t - ts) - delay) : 0;
            if (best == 0 || err < bestErr || (err == bestErr && ts > bestT)) { bestT = ts; best = su; bestErr = err; }
        }
        if (!best) return;
        const auto si = trigByUid_.find(best);
        if (si == trigByUid_.end()) return;
        const int ga0 = x.tmodctr > 0 ? x.tmodctr : x.target, center0 = x.center;
        for (const auto& kv : trigs_[si->second].remapTo) {
            if (x.target == kv.first) { x.target = kv.second; break; }
        }
        for (const auto& kv : trigs_[si->second].remapTo) {
            if (x.center == kv.first) { x.center = kv.second; break; }
        }
        for (const auto& kv : trigs_[si->second].remapTo) {
            if (x.tmodctr == kv.first) { x.tmodctr = kv.second; break; }
        }

        if (remapMainObj) {
            if ((x.tmodctr > 0 ? x.tmodctr : x.target) != ga0) x.mvaCol = false;
            if (x.center != center0) x.ctrCol = false;
        }
    }

    void toggleGroupTriggered(int group, bool activate, int uid) {
        toggle(group, activate, uid);
        if (activate) { const int keepSp = curSpawnUid_; curSpawnUid_ = uid; spawnGroup(group, false, 0.0); curSpawnUid_ = keepSp; }
    }

    void updateCountForItem(int item, int now) {
        if (item < 0) item = 0; if (item > 9999) item = 9999;
        int& current = itemCount_[item];
        const bool descending = current > now;
        current = now;
        const auto rg = countReg_.find(item);
        if (rg == countReg_.end()) return;
        auto& entries = rg->second;

        std::sort(entries.begin(), entries.end(), [descending](const CountEntry& a, const CountEntry& b) {
            return descending ? b.target < a.target : a.target < b.target;
        });

        for (size_t i = 0; i < entries.size();) {
            CountEntry& e = entries[i];
            if (e.last != now) {
                const int old = e.last;
                e.last = now;
                if ((e.target > old && e.target <= now) || (e.target < old && e.target >= now)) {
                    const CountEntry fired = e;
                    if (!fired.multi) entries.erase(entries.begin() + i);
                    toggleGroupTriggered(fired.group, fired.activate, fired.trigUid);
                    if (!fired.multi) continue;
                }
            }
            ++i;
        }
    }
    void fireItems(long long t) {
        const auto it = itemAt_.find(t);
        if (it == itemAt_.end()) return;
        for (const auto& e : it->second) { updateCountForItem(e.first, itemCountOf(e.first) + e.second); ++itemsFed; }
    }

    void fireTouch(long long t, bool button) {
        if (!touchFed_) return;
        const auto it = touchAt_.find(t);
        if (it == touchAt_.end()) return;
        const std::vector<int> calls = it->second;
        for (int uid : calls) {
            const bool late = lateAt_.count({t, uid}) > 0;
            if (late != button) continue;
            const auto ti = trigByUid_.find(uid);
            if (ti == trigByUid_.end()) continue;
            const TrigDef x = trigs_[ti->second];
            if (!x.touch || !modelled_.count(x.uid)) continue;
            if (g_touchCallLog) { const auto bl = byUid.find(x.uid); std::printf("touchcall: step=%lld uid=%d own_on=%d skipped=%d\n", t, x.uid, (bl != byUid.end() && objs[bl->second].on()) ? 1 : 0, (g_touchOwnOff && bl != byUid.end() && !objs[bl->second].on()) ? 1 : 0); }
            if (g_touchOwnOff) { const auto bo = byUid.find(x.uid); if (bo != byUid.end() && !objs[bo->second].on()) { g_touchOwnOffSkipped.fetch_add(1, std::memory_order_relaxed); continue; } }
            curLate_ = late;
            touchCall_ = true;
            fire(x);
            touchCall_ = false;
            curLate_ = false;
        }
    }

    void stepTimers() {
        if (timers_.empty()) return;
        const float dt = (float)((1.0 / kTicksPerSecond) * warp_);
        std::vector<int> items;
        items.reserve(timers_.size());
        for (const auto& kv : timers_) items.push_back(kv.first);

        std::sort(items.begin(), items.end(), [&](int a, int b) { return timers_.find(a)->second.seq < timers_.find(b)->second.seq; });
        for (const int item : items) {
            const auto it = timers_.find(item);
            if (it == timers_.end() || !it->second.running || it->second.paused) continue;
            TimerSt& m = it->second;
            const double old = m.time;
            const float step = m.ignoreTW ? dt / (float)warp_ : dt;
            const double now = (double)m.mod * (double)step + old;
            m.time = now;
            if (m.stopOn && ((old < m.stop && m.stop <= now) || (m.stop < old && now <= m.stop))) {
                m.time = m.stop;
                m.running = false;
                if (m.target > 0) {
                    const int target = m.target, uid = m.trigUid; const SpawnRemap keys = m.remap;
                    const int keepSp = curSpawnUid_; const SpawnRemap keepR = curRemap_;
                    curSpawnUid_ = uid; curRemap_ = keys;
                    spawnGroup(target, false, 0.0);
                    curRemap_ = keepR; curSpawnUid_ = keepSp;
                    ++timerSpawns;
                }
            }
        }
    }

    void updateSpawns(size_t from = 0) {

        SpawnPhaseScope phase(spawnDedupePhase_, SpawnPhase::Head);
        if (pendLen_ == 0) return;
        const double dt = (double)physicsStepDt();
        const size_t n = pendLen_;
        for (size_t i = from; i < n; ++i) {

            if (!pending_[i].done) {
                if (pending_[i].paused) continue;
                pending_[i].time += dt;
                pending_[i].done = pending_[i].delay <= pending_[i].time;
            }
            if (pending_[i].done) {
                const PendingSpawn p = pending_[i];
                const double over = p.time - p.delay;
                const SpawnRemap keepR = curRemap_;
                curRemap_ = p.remap;
                if (p.objUid) spawnObject(p.objUid, over);
                else { const int keepSp = curSpawnUid_; curSpawnUid_ = p.trigUid; spawnGroup(p.group, p.ordered, over); curSpawnUid_ = keepSp; }
                curRemap_ = keepR;
                if (spawnLoopHalted_) break;
            }
        }
        size_t keep = 0;
        for (size_t i = 0; i < pendLen_; ++i) if (!pending_[i].done) { if (keep != i) pending_[keep] = pending_[i]; ++keep; }
        pendLen_ = keep;
    }

    void spawnObject(int uid, double over) {
        if (spawnLoopHalted_) return;
        const auto bi = byUid.find(uid);
        if (bi == byUid.end() || !objs[bi->second].on()) return;
        if (!watch_.empty()) { const auto wi = watch_.find(uid); if (wi != watch_.end() && (wi->second || watchOnce_.insert(uid).second)) watchReach.push_back({curTick_, uid}); }
        if (fedSpawn_.count(uid)) return;
        const auto ti = trigByUid_.find(uid);
        if (ti == trigByUid_.end()) return;
        const TrigDef x = trigs_[ti->second];
        if (!x.spawn) return;
        if (!modelled_.count(x.uid)) {
            if (timeCover && lateTrig_.count(x.uid)) lateFire(x);
            if (x.multi || spawnedOnce_.insert(x.uid).second) spawnReach.push_back({curTick_, x.uid});
            return;
        }
        if (!x.multi && !spawnedOnce_.insert(x.uid).second && !(g_tpRespawn && x.id == 3022)) return;
        const double keep = curOvershoot_;
        curOvershoot_ = over;
        spawnFires.push_back({curTick_, x.uid});
        { static const bool tsFire = std::getenv("TSFIRE") != nullptr;
          if (tsFire) std::fprintf(stderr, "tsfire %lld %d\n", (long long)curTick_, x.uid); }
        if (curRemap_.groups.empty()) fire(x);
        else { TrigDef y = x; applyRemapKeys(y, curRemap_.groups, remapMainObj); fire(y); }
        curOvershoot_ = keep;
    }

    double curExtraDelay_ = 0.0;
    void spawnGroup(int g, bool ordered = false, double over = 0.0) {
        const auto gb = groupBit.find(g);
        if (spawnLoopHalted_ || (gb != groupBit.end() && !gb->second)) return;
        if (spawnDepth_ > 32 || pendLen_ > 100000) {
            guardHit(spawnDepth_ > 32 ? "trigshadow spawnGroup: the spawn depth" : "trigshadow spawnGroup: the pending queue", spawnDepth_ > 32 ? 32 : 100000, "a Spawn group was not spawned");
            return;
        }

        SpawnTick& tick = spawnDedupePhase_ == SpawnPhase::NextHead ? spawnedNext_ : spawnedStep_;
        auto& seen = spawnDedupePhase_ == SpawnPhase::Body ? tick.body : tick.head;
        if (!seen.insert({g, spawnGroupBySource ? curSpawnUid_ : 0, curRemap_.origin}).second) {
            if (++tick.duplicates > 10000) spawnLoopHalted_ = true;
            return;
        }
        ++spawnDepth_;
        auto spawnOrderedMember = [&](int uid, float x, float x0) {

            const float dx = x - x0;
            float d = (float)((double)dx / 311.5801086425781 - over);
            if (d <= 0.0f) { spawnObject(uid, 0.0); return; }
            if (curExtraDelay_ != 0.0) d += (float)curExtraDelay_;
            PendingSpawn p;
            p.remap = curRemap_;
            p.objUid = uid; p.delay = (double)d;
            p.trigUid = curSpawnUid_;
            pendPush(p);
        };
        const auto native = ordered ? orderedSpawnMembers_.find(g) : orderedSpawnMembers_.end();
        const auto m = members.find(g);
        if (native != orderedSpawnMembers_.end()) {

            const auto& list = native->second;
            if (!list.empty()) {
                spawnObject(list.front().uid, 0.0);
                for (size_t i = 1; i < list.size() && !spawnLoopHalted_; ++i)
                    spawnOrderedMember(list[i].uid, list[i].x, list.front().x);
            }
        } else if (m != members.end()) {
            const std::vector<size_t> list = m->second;

            float x0 = 0.f;
            if (ordered) {
                bool any = false;
                for (size_t i : list) {
                    const auto ti = trigByUid_.find(objs[i].uid);
                    if (ti == trigByUid_.end() || !trigs_[ti->second].spawn) continue;
                    const float xk = (float)trigs_[ti->second].cx;
                    if (!any || xk < x0) { x0 = xk; any = true; }
                }
            }
            for (size_t i : list) {
                if (spawnLoopHalted_) break;
                const auto ti = trigByUid_.find(objs[i].uid);
                if (ti == trigByUid_.end() || !trigs_[ti->second].spawn) continue;
                if (!ordered) { spawnObject(objs[i].uid, over); continue; }
                spawnOrderedMember(objs[i].uid, (float)trigs_[ti->second].cx, x0);
            }
        }
        --spawnDepth_;
    }

    int attemptNo_ = 1;

    double itemValue(int mode, int item) const { return mode == 5 ? (double)attemptNo_ : mode == 1 ? (double)itemCountOf(item) : 0.0; }

    bool itemCompare(const TrigDef& t) const {
        const int m1 = t.i1mode < 1 ? 1 : t.i1mode, o1 = t.res1 < 1 ? 3 : t.res1, o2 = t.res2 < 1 ? 3 : t.res2;
        const float f16 = std::roundf(t.mod1 * 1000.0f) / 1000.0f, f17 = std::roundf(t.mod2 * 1000.0f), f18 = std::roundf(t.tol * 1000.0f) / 1000.0f;
        const bool useItem2 = !(t.i2mode == 0 || (t.item2 < 1 && (unsigned)(t.i2mode - 3) > 1u));
        double L = itemValue(m1, t.item1);
        if (o1 == 1) L += (double)f16; else if (o1 == 2) L -= (double)f16; else if (o1 == 3) L *= (double)f16; else if (o1 == 4) L = f16 == 0.0f ? 0.0 : L / (double)f16; else L = 0.0;
        if (t.rnd1 == 1) L = std::round(L); else if (t.rnd1 == 2) L = std::floor(L); else if (t.rnd1 == 3) L = std::ceil(L);
        if (t.sgn1 == 1) L = std::fabs(L); else if (t.sgn1 == 2) L = -std::fabs(L);
        double R = (double)(f17 / 1000.0f);
        if (useItem2) {
            const double d = itemValue(t.i2mode, t.item2);
            if (o2 == 1) R = d + R; else if (o2 == 2) R = d - R; else if (o2 == 3) R = d * R; else if (o2 == 4) R = R == 0.0 ? 0.0 : d / R; else R = 0.0;
        }
        if (t.rnd2 == 1) R = std::round(R); else if (t.rnd2 == 2) R = std::floor(R); else if (t.rnd2 == 3) R = std::ceil(R);
        if (t.sgn2 == 1) R = std::fabs(R); else if (t.sgn2 == 2) R = -std::fabs(R);
        const double tl = (double)f18;
        switch (t.res3) {
            case 0: return std::fabs(L - R) <= tl;
            case 1: return !(tl + L < R) && !(tl + L == R);
            case 2: return R <= tl + L;
            case 3: return !(R < L - tl) && !(R == L - tl);
            case 4: return L - tl <= R;
            case 5: return !(std::fabs(L - R) < tl) && !(std::fabs(L - R) == tl);
            default: return false;
        }
    }

    void fireItemEdit(const TrigDef& t) {
        int m1 = t.i1mode, m2 = t.i2mode, id1 = t.item1, id2 = t.item2;
        const int tm = t.edTmode < 1 ? 1 : t.edTmode, tgt = t.pkItem;
        const int r2 = t.res2 < 1 ? 1 : t.res2, r3 = t.res3 < 3 ? 3 : t.res3;
        const float f16 = std::roundf(t.mod1 * 1000.0f) / 1000.0f;
        if (tgt < 1 && tm != 3) return;
        bool u1 = !(m1 == 0 || (id1 < 1 && (unsigned)(m1 - 3) > 1u));
        bool u2 = !(m2 == 0 || (id2 < 1 && (unsigned)(m2 - 3) > 1u));
        if (!u1 && u2) { u1 = true; u2 = false; id1 = id2; m1 = m2; }
        double d1 = itemValue(m1, id1);
        const double d2 = itemValue(m2, t.item2);
        const double dT = itemValue(tm, tgt);
        if (u2) {
            if (r2 == 1) d1 = d1 + d2; else if (r2 == 2) d1 = d1 - d2; else if (r2 == 3) d1 = d1 * d2; else if (r2 == 4) d1 = d2 == 0.0 ? 0.0 : d1 / d2; else d1 = 0.0;
        }
        double X = (double)f16;
        if (u1) {
            if (r3 == 1) X = d1 + X; else if (r3 == 2) X = d1 - X; else if (r3 == 3) X = d1 * X; else if (r3 == 4) X = X == 0.0 ? 0.0 : d1 / X; else X = 0.0;
        }
        if (t.rnd1 == 1) X = std::round(X); else if (t.rnd1 == 2) X = std::floor(X); else if (t.rnd1 == 3) X = std::ceil(X);
        if (t.sgn1 == 1) X = std::fabs(X); else if (t.sgn1 == 2) X = -std::fabs(X);
        double V = X;
        if (t.res1 != 0) {
            if (t.res1 == 1) V = X + dT; else if (t.res1 == 2) V = dT - X; else if (t.res1 == 3) V = X * dT; else if (t.res1 == 4) V = X == 0.0 ? 0.0 : dT / X; else V = 0.0;
        }
        if (t.rnd2 == 1) V = std::round(V); else if (t.rnd2 == 2) V = std::floor(V); else if (t.rnd2 == 3) V = std::ceil(V);
        if (t.sgn2 == 1) V = std::fabs(V); else if (t.sgn2 == 2) V = -std::fabs(V);
        if (tm == 1) updateCountForItem(tgt, (int)V);
    }

    long agreeMember(int g, int axis) const {
        const auto m = members.find(g);
        if (m == members.end() || m->second.size() < 2) return -1;
        const ObjState& f0 = objs[m->second.front()];
        for (size_t k : m->second) {
            const ObjState& o = objs[k];
            if (axis != 2 && (float)o.x != (float)f0.x) return -1;
            if (axis != 1 && (float)o.y != (float)f0.y) return -1;
        }
        return (long)m->second.front();
    }
    TrigDef moveToOf(const TrigDef& t) const {
        TrigDef u = t;
        u.mvtgt = false; u.lockPX = u.lockPY = false; u.lockPlayer = false;
        auto sole = [&](int g) -> long { const auto m = members.find(g); return m != members.end() && m->second.size() == 1 ? (long)m->second.front() : -1; };

        long b = -1;
        if (t.ctrCol) { if (t.ctrObj > 0) { const auto bi = byUid.find(t.ctrObj); if (bi != byUid.end()) b = (long)bi->second; } else if (t.ctrObj == -1 && moveToAnyMember) b = agreeMember(t.center, t.mvaxis); }
        else b = sole(t.center);
        long a = -1;
        if (t.mvaCol) { if (t.mvaObj > 0) { const auto ai = byUid.find(t.mvaObj); if (ai != byUid.end()) a = (long)ai->second; } else if (t.mvaObj == -1 && moveToAnyMember) a = agreeMember(t.tmodctr > 0 ? t.tmodctr : t.target, t.mvaxis); }
        else a = sole(t.tmodctr > 0 ? t.tmodctr : t.target);
        float wx = 0.0f, wy = 0.0f;
        if (a >= 0 && (t.tpCol ? t.tpPlayer : t.center == 0)) {
            wx = (float)curPx_ - (float)objs[(size_t)a].x; wy = (float)curPy_ - (float)objs[(size_t)a].y;
        } else if (a >= 0 && b >= 0 && a != b) { wx = (float)objs[(size_t)b].x - (float)objs[(size_t)a].x; wy = (float)objs[(size_t)b].y - (float)objs[(size_t)a].y; }
        if (t.mvaxis == 1) wy = 0.0f;
        if (t.mvaxis == 2) wx = 0.0f;
        u.ox = (double)wx; u.oy = (double)wy;
        return u;
    }

public:

    bool firstMemberY(int g, float* y, int* why = nullptr) const {
        if (why) *why = 0;
        if (g <= 0) { if (why) *why = 1; return false; }
        const auto m = members.find(g);
        if (m == members.end() || m->second.empty()) { if (why) *why = 3; return false; }
        size_t best = m->second.front();
        for (size_t k : m->second) if (objs[k].rank >= 0 && (objs[best].rank < 0 || objs[k].rank < objs[best].rank)) best = k;
        if (!coveredObject(best)) { if (why) *why = 2; return false; }
        if (objs[best].blind) { if (why) *why = 4; return false; }
        *y = (float)objs[best].y; return true;
    }

    bool firstMemberPos(int g, float* x, float* y) const {
        float yy = 0.0f;
        if (!firstMemberY(g, &yy)) return false;
        const auto m = members.find(g);
        size_t best = m->second.front();
        for (size_t k : m->second) if (objs[k].rank >= 0 && (objs[best].rank < 0 || objs[k].rank < objs[best].rank)) best = k;
        *x = (float)objs[best].x; *y = yy; return true;
    }

    void setStepCam(const Cam& c) { cam = c; prevCam_ = c; }

    bool voidPrevCam(std::vector<size_t>& area, std::vector<size_t>& lock) {
        if (!prevCam_.ok) return false;
        auto addGroup = [&](int g, std::vector<size_t>& out) { const auto m = members.find(g); if (m != members.end()) out.insert(out.end(), m->second.begin(), m->second.end()); };
        for (int di : areaInsts_) {
            const auto a = areaDefs_.find(di);
            if (a == areaDefs_.end() || a->second.special > -3) continue;
            if (a->second.index < 1) { addGroup(a->second.target, area); continue; }
            const auto pl = areaArrays_.find(a->second.index - 1);
            if (pl != areaArrays_.end()) for (int uid : pl->second) { const auto bi = byUid.find(uid); if (bi != byUid.end()) area.push_back(bi->second); }
        }
        for (const Cmd& c : cmds_) if ((c.lockCX || c.lockCY) && !c.done) addGroup(c.target, lock);
        prevCam_.ok = false; prevCam_.okY = false;
        return true;
    }
    bool moveToAnyMember = true;
    bool collisionModel = false;
    struct CollBlock { int uid; int blockId; double w, h; };
    SharedConst<std::vector<CollBlock>> collBlocks;
    void addCollisionBlock(int uid, int blockId, double w, double h) { collBlocks.mut().push_back({uid, blockId, w, h}); }
    long long collEnters = 0;
    struct CollAction { int hi, lo, target; bool activate, onExit; int trigUid; };
    std::vector<CollAction> collActions_;
    std::map<long long, std::vector<std::pair<int, bool>>> collAt_;
    std::map<std::pair<int, int>, bool> collActive_;
    void registerCollision(const TrigDef& t) {
        int hi = t.collA, lo = t.collB;
        if (hi < lo) std::swap(hi, lo);
        collActions_.push_back({hi, lo, t.target, t.collActivate, t.collPlayer && t.collOnExit, t.uid});
    }
    void playerContact(int blockId, bool enter) {
        for (size_t k = 0; k < collActions_.size(); ++k) {
            const CollAction a = collActions_[k];
            if (a.onExit == enter || a.hi != 10000 || a.lo != blockId) continue;
            const size_t had = spawnFires.size();
            toggle(a.target, a.activate, a.trigUid);
            if (a.activate) { const int keepSp = curSpawnUid_; curSpawnUid_ = a.trigUid; spawnGroup(a.target, false, 0.0); curSpawnUid_ = keepSp; }
            ++contactCalls;
            static const bool dbg = std::getenv("COLLDUMP") != nullptr;
            if (dbg) { std::string u; for (size_t f = had; f < spawnFires.size(); ++f) u += " " + std::to_string(spawnFires[f].second) + "@" + std::to_string((long long)spawnFires[f].first); std::fprintf(stderr, "collcontact: step %lld block %d %s trigger %d group %d spawned%s\n", (long long)curTick_, blockId, enter ? "enter" : "exit", a.trigUid, a.target, u.c_str()); }
        }
    }
    void objectsCollided(int idA, int idB) {
        if (idA >= 0x2712 || idB >= 0x2712) return;
        const int hi = std::max(idA, idB), lo = std::min(idA, idB);
        const auto key = std::make_pair(hi, lo);
        const auto ai = collActive_.find(key);
        if (ai != collActive_.end()) { ai->second = true; return; }
        ++collEnters;
        for (size_t k = 0; k < collActions_.size(); ++k) {
            const CollAction a = collActions_[k];
            if (a.onExit || a.hi != hi || a.lo != lo) continue;
            toggle(a.target, a.activate, a.trigUid);
            if (a.activate) { const int keepSp = curSpawnUid_; curSpawnUid_ = a.trigUid; spawnGroup(a.target, false, 0.0); curSpawnUid_ = keepSp; }
        }
        collActive_[key] = true;
    }
    void stepCollisions() {
        if (collBlocks.empty() || collActions_.empty()) { if (!collActive_.empty()) collActive_.clear(); return; }
        for (auto& kv : collActive_) kv.second = false;
        auto rectOf = [&](const CollBlock& b, float& x0, float& x1, float& y0, float& y1) -> bool {
            const auto bi = byUid.find(b.uid);
            if (bi == byUid.end() || !objs[bi->second].on()) return false;
            const ObjState& o = objs[bi->second];
            x0 = (float)o.x - (float)b.w * 0.5f; x1 = x0 + (float)b.w; y0 = (float)o.y - (float)b.h * 0.5f; y1 = y0 + (float)b.h;
            return true;
        };
        for (size_t i = 0; i < collBlocks.size(); ++i) {
            float ax0, ax1, ay0, ay1;
            if (!rectOf(collBlocks[i], ax0, ax1, ay0, ay1)) continue;
            for (size_t j = i + 1; j < collBlocks.size(); ++j) {
                float bx0, bx1, by0, by1;
                if (!rectOf(collBlocks[j], bx0, bx1, by0, by1)) continue;
                if (bx0 <= ax1 && ax0 <= bx1 && by0 <= ay1 && ay0 <= by1) objectsCollided(collBlocks[i].blockId, collBlocks[j].blockId);
            }
        }
        for (auto it = collActive_.begin(); it != collActive_.end();) {
            if (!it->second) it = collActive_.erase(it); else ++it;
        }
    }
private:
    void fire(const TrigDef& t0) {
        if (timeCover && lateTrig_.count(t0.uid)) { lateFire(t0); return; }
        if (t0.id == 901 && t0.mvtgt && !t0.dynmode) { fireNow(moveToOf(t0)); return; }
        fireNow(t0);
    }
    void fireNow(const TrigDef& t) {
        if (drawOnFollow && t.id == 3016) {

            const auto af = members.find(t.target);
            if (af != members.end() && !af->second.empty()) pendDraw_.push_back(stepNo_ + 1);
        }
        ++fired;
        if (t.id == 901 && t.silent) {
            const auto it = members.find(t.target);
            if (it != members.end()) {
                const double dx = (double)(float)t.ox, dy = (double)(float)t.oy;
                for (size_t i : it->second) {
                    ObjState& o = objs.mut(i);
                    if (dx != 0.0 && !o.areaXLock) o.x += dx;
                    if (dy != 0.0) o.y += dy;
                    o.lastTrig = t.uid; o.lastTrigId = t.id;
                }
            }
        } else if (t.id == 901) {
            Cmd c;
            c.dx = (t.lockPX || (t.lockCX && t.camLockOk)) ? 0.0 : t.ox; c.dy = (t.lockPY || (t.lockCY && t.camLockOk)) ? 0.0 : t.oy; c.dur = t.dur; c.kind = t.ease; c.rate = t.erate; c.target = t.target; c.uid = t.uid; c.id = t.id;
            c.lockPX = t.lockPX; c.lockPY = t.lockPY; c.lockCX = t.lockCX && t.camLockOk; c.lockCY = t.lockCY && t.camLockOk; c.modX = t.modX; c.modY = t.modY;
            if (!(t.ox != 0.0 || t.oy != 0.0 || t.lockPX || t.lockPY || c.lockCX || c.lockCY)) return;
            cmds_.push_back(c);
        } else if (t.id == 3033) {
            const auto kt = g_kfTable.find(t.uid);
            if (g_kfOn && kt != g_kfTable.end() && kfRuns(t.uid))
                for (size_t ti = 0; ti < kt->second.size(); ++ti) { Cmd c; c.kf = true; c.target = t.target; c.uid = t.uid; c.id = t.id; c.dur = kt->second[ti].cmdDur; c.kind = (int)ti; cmds_.push_back(c); }
        } else if (t.id == 1049) {
            if (t.togon >= 0) toggle(t.target, t.togon == 1, t.uid);
        } else if (t.id == 3604) {
            if (t.evOk) for (const int e : t.evList) { EvListener L; L.ev = e; L.key = t.evKey; L.target = t.target; L.trigUid = t.uid; L.remap = curRemap_; evListen_.push_back(L); }
        } else if (t.id == 1594) {
            if (t.togon >= 0) {
                if (!t.spawnOnly) toggle(t.target, t.togon == 1, t.uid);
                if (t.togon == 1) { const int keepSp = curSpawnUid_; const SpawnRemap keepR = curRemap_; const double keepX = curExtraDelay_; curSpawnUid_ = t.uid; curRemap_ = {}; curExtraDelay_ = curLate_ ? orbDelay : 0.0; spawnGroup(t.target, false, 0.0); curExtraDelay_ = keepX; curRemap_ = keepR; curSpawnUid_ = keepSp; }
            }
        } else if (t.id == 3640) {
            if (dp::g_fed3640 && t.target > 0) { const int keepSp = curSpawnUid_; const SpawnRemap keepR = curRemap_; const double keepX = curExtraDelay_; curSpawnUid_ = t.uid; curRemap_ = {}; curExtraDelay_ = curLate_ ? orbDelay : 0.0; spawnGroup(t.target, false, 0.0); curExtraDelay_ = keepX; curRemap_ = keepR; curSpawnUid_ = keepSp; }
        } else if (t.id == 3614) {
            if (t.tmOk) {
                const auto it = timers_.find(t.tmItem);
                if (it == timers_.end()) {
                    TimerSt m; m.time = (double)(float)t.tmStart; m.running = !t.tmStartPaused; m.mod = t.tmMod; m.ignoreTW = t.tmIgnoreTW; m.stop = (double)(float)t.tmStop; m.stopOn = t.tmStopOn;
                    m.target = t.target; m.trigUid = t.uid; m.remap = curRemap_; m.seq = ++timerSeq_;
                    timers_[t.tmItem] = m;
                } else {
                    TimerSt& m = it->second;
                    m.running = !t.tmStartPaused; m.mod = t.tmMod; m.ignoreTW = t.tmIgnoreTW; m.stop = t.tmStop; m.stopOn = t.tmStopOn; m.target = t.target; m.trigUid = t.uid;
                    if (!t.tmDontOverride) m.time = t.tmStart;
                }
            }
        } else if (t.id == 1268) {
            if (!spawnDelayKnown(t)) return;
            float delay = (float)t.sdelay;
            if (t.srange != 0.f) {

                const unsigned r15 = drawTriggerR15();
                const float r = (float)r15 / 32767.f;
                const float variation = ((r + r) - 1.f) * t.srange;
                delay = std::max(0.f, delay + variation);
            }

            const float d = (float)((double)delay - curOvershoot_);
            const SpawnRemap keys = spawnRemapOf(t, curRemap_);
            if (!(d > 0.0f)) { const int keepSp = curSpawnUid_; const SpawnRemap keepR = curRemap_; curSpawnUid_ = t.uid; curRemap_ = keys; spawnGroup(t.target, t.sordd, d < 0.0f ? -(double)d : 0.0); curRemap_ = keepR; curSpawnUid_ = keepSp; }

            else if (t.target > 0) { PendingSpawn p; p.group = t.target; p.ordered = t.sordd; p.delay = (double)d; p.trigUid = t.uid; p.remap = keys; pendPush(p); }
        } else if (t.id == 3607) {
            const int key = t.seqUnique ? curRemap_.origin : 0;
            SeqState& s = seq_[(long long)t.uid * 4294967296LL + (unsigned)key];
            const float lastT = s.has ? s.lastT : -1.0f;
            int idx = s.idx;
            const float dt = (float)(levelTime_ - (double)lastT);
            const float minInt = (float)t.seqMinInt, reset = (float)t.seqReset;
            if (minInt <= 0.0f || lastT < 0.0f || minInt <= dt) {
                if (idx > 0 && reset > 0.0f && 0.0f <= lastT && reset < dt) {
                    if (t.seqResetMode == 0) idx = 0;
                    else { const float f = std::floor(dt / reset); const float v = (float)idx - f; idx = (int)(0.0f <= v ? v : 0.0f); }
                }
                s.lastT = (float)levelTime_; s.has = true;
                int total = 0; for (const auto& e : t.seqTargets) total += e.second;
                idx += 1;
                if (total < idx) {
                    if (t.seqMode == 0) return;
                    if (t.seqMode == 1) idx = 1; else if (t.seqMode == 2) idx = total;
                }
                int group = 0, acc = 0;
                for (const auto& e : t.seqTargets) { acc += e.second; if (idx <= acc) { group = e.first; break; } }
                s.idx = idx;
                const int keepSp = curSpawnUid_;
                curSpawnUid_ = t.uid;
                spawnGroup(group, false, 0.0);
                curSpawnUid_ = keepSp;
            }
        } else if (t.id == 1912 && t.randOk && t.randFixed) {
            const int group = (float)t.randChance < 0.0f ? t.center : t.target;
            if (group > 0) { const int keepSp = curSpawnUid_; curSpawnUid_ = t.uid; spawnGroup(group, false, 0.0); curSpawnUid_ = keepSp; }
        } else if ((t.id == 1912 || t.id == 2068) && t.randOk) {
            const unsigned r15 = drawTriggerR15();
            const float r = (float)r15 / 32767.0f;
            int group = 0;
            if (t.id == 1912) group = (float)t.randChance < r * 100.0f ? t.center : t.target;
            else {
                int sum = 0; for (const auto& e : t.seqTargets) sum += e.second;
                const int x = (int)std::round(r * (float)sum);
                int acc = 0;
                for (const auto& e : t.seqTargets) { acc += e.second; if (x <= acc) { group = e.first; break; } }
            }
            if (g_randLogReplay && !g_randLogFile.empty()) if (FILE* lf = std::fopen(g_randLogFile.c_str(), "a")) { std::string cands; if (t.id == 2068) for (const auto& e : t.seqTargets) cands += (cands.empty() ? "" : ".") + std::to_string(e.first); else cands = std::to_string(t.target) + "." + std::to_string(t.center); std::fprintf(lf, "%lld,%d,%d,%u,%d,%llu,%s\n", stepNo_, t.uid, t.id, r15, group, (unsigned long long)(rng_ & 0xffffffffULL), cands.c_str()); std::fclose(lf); }
            if (group > 0) { const int keepSp = curSpawnUid_; curSpawnUid_ = t.uid; spawnGroup(group, false, 0.0); curSpawnUid_ = keepSp; }
        } else if (t.id == 2900) {
            if (t.rgSwarm && t.rgSwch >= 0) { activeChan_ = t.rgSwch; chanRev_[t.rgSwch] = (unsigned)(t.rgDir - 2) < 2u; }
            if (!t.rgChanOnly) vertical_ = t.rgDir == 1 || t.rgDir == 2;
        } else if (t.id == 1932) {
            events.push_back({curTick_, t.uid, t.id, t.raw, lateRaise_});
            g_pcSpawnShadowFiredN.fetch_add(1, std::memory_order_relaxed); g_pcSpawnShadowFiredT.store(curTick_, std::memory_order_relaxed);
        } else if (t.id == 3022) {
            if (!(g_tpResetSkip && curTick_ <= 1)) events.push_back({curTick_, t.uid, t.id, t.raw, g_tpLate && lateRaise_});
        } else if (t.id == 2066) {
            gravChanges.push_back({curTick_, t.gpl, t.gmod, t.uid, touchCall_});
        } else if (t.id == 2899) {
            if (t.optp1 != 0) { controlsDisabled[0] = t.optp1 == 1; ctrlChanges.push_back({curTick_, 0, controlsDisabled[0]}); }
            if (t.optp2 != 0) { controlsDisabled[1] = t.optp2 == 1; ctrlChanges.push_back({curTick_, 1, controlsDisabled[1]}); }
        } else if (t.id == 1612 || t.id == 1613) {
            playerHidden = t.id == 1612;
            hiddenChanges.push_back({curTick_, playerHidden});
        } else if (t.id == 1616) {
            {

                const auto gm = members.find(t.target);
                if (gm != members.end())
                    for (size_t oi : gm->second) {
                        const auto ti = trigByUid_.find(objs[oi].uid);
                        if (ti == trigByUid_.end()) continue;
                        const TrigDef& x = trigs_[ti->second];
                        if (x.id == 901 || x.id == 1346) {
                            for (Cmd& c : cmds_) {
                                if (c.uid != x.uid) continue;
                                if (t.stopMode == 0) c.done = true; else c.paused = t.stopMode == 1;
                            }
                        } else if (x.id == 1268) {
                            if (t.stopMode == 0) {
                                for (size_t k = 0; k < pendLen_;) {
                                    if (pending_[k].trigUid != x.uid) { ++k; continue; }
                                    for (size_t m = k; m + 1 < pendLen_; ++m) pending_[m] = pending_[m + 1];
                                    --pendLen_;
                                }
                            }
                            else for (size_t k = 0; k < pendLen_; ++k) if (pending_[k].trigUid == x.uid) pending_[k].paused = t.stopMode == 1;
                        } else if (x.id == 3614) {
                            for (auto it = timers_.begin(); it != timers_.end();) {
                                if (it->second.trigUid != x.uid) { ++it; continue; }
                                if (t.stopMode == 0) it = timers_.erase(it); else { it->second.paused = t.stopMode == 1; ++it; }
                            }
                        }
                    }
            }
            if (t.stopMode == 0 && !t.touch && !t.spawn && (t.chan == 0 || chanModel_)) {
                areaInsts_.erase(std::remove_if(areaInsts_.begin(), areaInsts_.end(), [&](int au) {
                    const auto bi = byUid.find(au);
                    if (bi == byUid.end()) return false;
                    for (int g : objs[bi->second].groups) if (g == t.target) return true;
                    return false;
                }), areaInsts_.end());
            }
        } else if (t.id == 1815) {
            if (collisionModel) registerCollision(t);
        } else if (t.id == 3620) {
            const int g = itemCompare(t) ? t.target : t.center;
            if (g > 0) { const int keepSp = curSpawnUid_; curSpawnUid_ = t.uid; spawnGroup(g, false, 0.0); curSpawnUid_ = keepSp; }
        } else if (t.id == 3619) {
            fireItemEdit(t);
        } else if (t.id == 1817) {
            const int cur = itemCountOf(t.pkItem);
            if (t.pkMode == 1) updateCountForItem(t.pkItem, (int)std::roundf((float)cur * t.pkFactor));
            else if (t.pkMode == 2) { if (t.pkFactor != 0.0f) updateCountForItem(t.pkItem, (int)std::roundf((float)cur / t.pkFactor)); }
            else updateCountForItem(t.pkItem, t.pkOverride ? t.pkCount : cur + t.pkCount);
        } else if (t.id == 3641) {
            if (!t.psAll) {
                if (t.psEnable) persistItems_.insert(t.pkItem); else persistItems_.erase(t.pkItem);
                if (t.psReset) updateCountForItem(t.pkItem, 0);
            } else {
                if (t.psReset) { const std::set<int> all = persistItems_; for (int it : all) updateCountForItem(it, 0); }
                if (!t.psEnable) persistItems_.clear();
            }
        } else if (t.id == 3024) {
            for (auto it = areaInsts_.begin(); it != areaInsts_.end();) {
                const auto fx = areaFx_.find(*it);
                if (fx != areaFx_.end() && fx->second == t.target) { it = areaInsts_.erase(it); if (t.target > 0) break; }
                else ++it;
            }
        } else if (t.id >= 3011 && t.id <= 3015) {
            fireAreaEdit(t);
        } else if (t.id == 1611) {
            CountEntry e; e.multi = t.cntMulti; e.activate = t.cntAct; e.last = itemCountOf(t.cntItem); e.target = t.cntCount; e.group = t.target; e.trigUid = t.uid;
            countReg_[t.cntItem < 0 ? 0 : (t.cntItem > 9999 ? 9999 : t.cntItem)].push_back(e);
        } else if (t.id == 1811) {
            const int n = itemCountOf(t.cntItem);
            const bool ok = t.cntMode == 0 ? n == t.cntCount : (t.cntMode == 1 ? t.cntCount < n : (t.cntMode == 2 ? n < t.cntCount : false));
            if (ok) toggleGroupTriggered(t.target, t.cntAct, t.uid);
        } else if (t.id == 3006 || t.id == 3008) {
            if (areaDefs_.count(t.uid)) {
                const auto bi = byUid.find(t.uid);
                if (bi == byUid.end() || objs[bi->second].on()) {
                    areaDefs_[t.uid] = areaOrig_.at(t.uid); areaTrans_.erase(t.uid); areaEO_.erase(t.uid);
                    areaInsts_.push_back(t.uid);
                }
            }
        } else if (t.id == 1935) {
            if (t.tw > 0.0) warp_ = std::clamp((float)t.tw, 0.1f, 2.0f);
        } else if (t.id == 1346) {
            Cmd c;
            c.uid = t.uid; c.id = t.id; c.lockrot = t.lockrot;
            c.rotate = true;
            c.total = t.deg + 360.0 * t.t360; c.dur = t.dur; c.kind = t.ease; c.rate = t.erate; c.target = t.target; c.center = t.center; c.ctrObj = t.ctrObj; c.ctrCol = t.ctrCol;

            if (rotReplace) for (Cmd& o : cmds_) if (o.rotate && !o.done && o.target == c.target && o.center == c.center) o.done = true;
            cmds_.push_back(c);
        } else if (t.id == 1347 && t.followOk) {
            Cmd c;
            c.uid = t.uid; c.id = t.id; c.follow = true; c.dur = t.dur; c.target = t.target; c.center = t.center; c.ctrObj = t.ctrObj; c.ctrCol = t.ctrCol; c.modX = t.fMx; c.modY = t.fMy;
            cmds_.push_back(c);
        } else if (t.id == 2067 && t.sclOk) {
            Cmd c;
            c.uid = t.uid; c.id = t.id; c.scale = true;
            c.sclX = t.sclX; c.sclY = t.sclY; c.dur = t.dur; c.kind = t.ease; c.rate = t.erate; c.target = t.target; c.center = t.center; c.ctrObj = t.ctrObj; c.ctrCol = t.ctrCol;

            if (t.sclRel) {
                size_t ci = 0; bool haveCentre = false;
                if (c.ctrCol) {
                    if (c.ctrObj > 0) { const auto bi = byUid.find(c.ctrObj); if (bi != byUid.end()) { ci = bi->second; haveCentre = true; } }
                } else {
                    const auto ct = c.center ? members.find(c.center) : members.end();
                    if (ct != members.end() && !ct->second.empty()) { ci = ct->second.front(); haveCentre = true; }
                }
                if (haveCentre) {
                    const double rx = (double)objs[ci].osx, ry = (double)objs[ci].osy;
                    if (rx != 0.0) c.sclX = (c.sclX - 1.0) / rx + 1.0;
                    if (ry != 0.0) c.sclY = (c.sclY - 1.0) / ry + 1.0;
                }
            }
            cmds_.push_back(c);
        }
    }

    void checkSpawnObjects(long long, double px, double py) {
        for (;;) {
            const auto qi = chanQ_.find(activeChan_);
            if (qi == chanQ_.end()) break;
            size_t& cur = chanIdx_[activeChan_];
            if (cur >= qi->second.size()) break;
            const TrigDef& t = trigs_[qi->second[cur]];
            const auto ri = chanRev_.find(activeChan_);
            const bool rev = ri != chanRev_.end() && ri->second;
            if (vertical_ && !pyKnown_) { ++queueWaits; ++g_vertWaitsY; break; }
            const double ref = vertical_ ? py : px, at = vertical_ ? t.cy : t.cx;
            if (rev ? (at < ref) : (ref < at)) { ++queueWaits; break; }
            ++cur;

            const auto bi = byUid.find(t.uid);
            if (bi == byUid.end() || objs[bi->second].on()) fire(t);
            if (spawnLoopHalted_) break;
        }
    }
};

}
}
