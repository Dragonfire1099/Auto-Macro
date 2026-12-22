
#pragma once
#include "dp/tickrate.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <cstring>
#include <vector>
#include "dp/trigshadow.hpp"
#include "dp/cam_y_static.hpp"

namespace dp::gdcam {

struct CamTrig {
    int id = 0, ord = 0;
    double x = 0.0;

    float to = 1.0f, dur = 0.0f, rate = 0.0f;
    int ease = 0;
    int mode = 0;
    float offX = 0.0f, offY = 0.0f;
    float tw = 1.0f;
    int grp = 0;

    int tgt = 0; bool follow = false, bez = false; float speed = 1.0f;

    int chan = 0, order = 0; double y = 0.0;
    std::vector<int> groups; bool yUnk = false;
    bool swarm = false, chanOnly = false; int swch = 0, dir = 0;
    float bz = 0.0f;
};

struct Chan {
    float v = 0.0f;
    bool on = false;
    float from = 0.0f, to = 0.0f, dur = 0.0f, el = 0.0f, rate = 0.0f;
    int ease = 0;
    float prev = 0.0f;
    void start(float to_, float dur_, int ease_, float rate_) {
        if (dur_ <= 0.0f) { v = to_; on = false; return; }
        from = v; to = to_; dur = dur_; el = 0.0f; ease = ease_; rate = rate_; on = true;
    }
    float step(float sec) {
        prev = v;
        if (!on) return v;
        el += sec;
        const float u = el < dur ? el / dur : 1.0f;
        v = from + (to - from) * (ease > 0 ? gdtrig::eased(u, ease, rate) : u);
        if (el >= dur) on = false;
        return v;
    }
};

struct CamLive {
    bool ok = false; int g = 0; float y = 0.0f;

    bool okPos = false; int pg = 0; float px = 0.0f, py = 0.0f;
};
inline bool g_camNoLive = false;

inline bool g_camFloorGd = false;

inline bool g_camFloorFresh = false;

inline bool g_camTpVoid = false;

inline bool g_camExitAxis = false;

inline bool g_camNoGroupSpawn = false;

inline bool g_camTouchRot = false;

inline bool g_camStaticNoTarget = false;
inline std::atomic<long long> g_camLiveAsked{0}, g_camLiveGot{0}, g_camLiveWhy[5] = {{0}, {0}, {0}, {0}, {0}};

struct CamState {
    Chan zoom, offX;
    double runMax = -1e18;
    int active = 0;
    bool yUnk = false;
    bool vertical = false, vertUnk = false;
    static constexpr int kMaxChan = 32;
    uint32_t cur[kMaxChan] = {};
    uint32_t revMask = 0;
    float tw = 1.0f;
    bool staticX = false;
    bool edgeX[3] = {false, false, false};
    int edgeG[3] = {0, 0, 0};
    long long n = 0;
    double lastX = -1e18;
    long long tpUntil = -1;
    long long exitUntil = -1;
    bool uncertain = false;

    Chan offY;
    bool staticY = false;
    Chan zoomY;
    int edgeTGrp = 0, edgeBGrp = 0;
    struct YStaticEv { long long n = -1; int tgt = 0; bool follow = false, bez = false; float dur = 0.0f, speed = 1.0f, easeRate = 2.0f, bz = 0.0f; int ease = 0; bool tgtKnown = false; float tgtY = 0.0f; bool liveWait = false; float startC = 0.0f; bool liveFollow = false, startOk = false; float cur = 0.0f, tprev = 0.0f; } yev;

    YStaticEv xev;

    bool liveNeed = false, liveOther = false, liveYNeed = false; float liveHalf = 0.0f, liveOff = 0.0f;

    bool zoomUnk = false, zoomClr = false; float zoomHold = -1e30f;
    bool cenYOk = false; float cenY = 0.0f;
    float cenX = -1e30f;

    static constexpr int kMaxFed = 4;
    int16_t pend[kMaxFed] = {};
    uint8_t nPend = 0;
    bool fedLost = false;
    uint32_t fedRead = 0;
    float cenXPrev = -1e30f;
    bool touchLatch = false;
    CamState() { zoom.v = zoom.prev = 1.0f; zoomY.v = zoomY.prev = 1.0f; }
};

static_assert(sizeof(CamState) == 544, "CamState changed: list the new member in camSame");
inline bool camSame(const CamState& a, const CamState& b) {
    const auto bits = [](const auto& x, const auto& y) { static_assert(sizeof x == sizeof y, ""); return std::memcmp(&x, &y, sizeof x) == 0; };
    const auto ch = [&](const Chan& x, const Chan& y) { return bits(x.v, y.v) && x.on == y.on && bits(x.from, y.from) && bits(x.to, y.to) && bits(x.dur, y.dur) && bits(x.el, y.el) && bits(x.rate, y.rate) && x.ease == y.ease && bits(x.prev, y.prev); };
    const auto ev = [&](const CamState::YStaticEv& x, const CamState::YStaticEv& y) {
        return x.n == y.n && x.tgt == y.tgt && x.follow == y.follow && x.bez == y.bez && bits(x.dur, y.dur) && bits(x.speed, y.speed) && bits(x.easeRate, y.easeRate) && bits(x.bz, y.bz) && x.ease == y.ease && x.tgtKnown == y.tgtKnown && bits(x.tgtY, y.tgtY)
            && x.liveWait == y.liveWait && bits(x.startC, y.startC) && x.liveFollow == y.liveFollow && x.startOk == y.startOk && bits(x.cur, y.cur) && bits(x.tprev, y.tprev);
    };
    return a.touchLatch == b.touchLatch && ch(a.zoom, b.zoom) && ch(a.offX, b.offX) && bits(a.runMax, b.runMax) && a.active == b.active && a.yUnk == b.yUnk && a.vertical == b.vertical && a.vertUnk == b.vertUnk && bits(a.cur, b.cur) && a.revMask == b.revMask && bits(a.tw, b.tw)
        && a.staticX == b.staticX && bits(a.edgeX, b.edgeX) && bits(a.edgeG, b.edgeG) && a.n == b.n && bits(a.lastX, b.lastX) && a.tpUntil == b.tpUntil && a.exitUntil == b.exitUntil && a.uncertain == b.uncertain && ch(a.offY, b.offY)
        && a.staticY == b.staticY && ch(a.zoomY, b.zoomY) && a.edgeTGrp == b.edgeTGrp && a.edgeBGrp == b.edgeBGrp && ev(a.yev, b.yev) && ev(a.xev, b.xev) && a.liveNeed == b.liveNeed && a.liveOther == b.liveOther && a.liveYNeed == b.liveYNeed
        && bits(a.liveHalf, b.liveHalf) && bits(a.liveOff, b.liveOff) && a.zoomUnk == b.zoomUnk && a.zoomClr == b.zoomClr && bits(a.zoomHold, b.zoomHold) && a.cenYOk == b.cenYOk && bits(a.cenY, b.cenY) && bits(a.cenX, b.cenX)
        && bits(a.pend, b.pend) && a.nPend == b.nPend && a.fedLost == b.fedLost && a.fedRead == b.fedRead && bits(a.cenXPrev, b.cenXPrev);
}

struct CamYTick {
    float zoom = 1.0f, offY = 0.0f, tw = 1.0f;
    bool staticY = false; int edgeTGrp = 0, edgeBGrp = 0;
    bool yev = false;

    CamState::YStaticEv st; long long k = 0;
    bool unkOff = false;
    bool unkCam = false;
};

class CamModel {
public:
    std::vector<CamTrig> trigs;
    std::vector<std::vector<size_t>> chanArr;
    bool loaded = false;
    bool useUnknown = true;
    double unknownStaticMinX = 1e18;
    double unknownYMinX = 1e18;
    double unknownMinX = 1e18;

    struct TouchZoom { double lo, hi; };
    std::vector<TouchZoom> touchZooms;

    std::vector<CamTrig> fedTrigs;
    struct SpawnCam { int id = 0; double x = 0.0, y = 0.0; bool multi = false; size_t rel = 0; };
    std::vector<SpawnCam> spawnCams;

    std::vector<char> bindTouch(const std::vector<std::pair<double, double>>& at) {
        std::vector<char> bound(at.size(), 0);
        for (Rel& r : rel) r.latched = false;
        for (size_t k = 0; k < at.size(); ++k) {
            Rel* one = nullptr; int n = 0;
            for (Rel& r : rel) if (r.rot && r.touch && std::fabs(r.x - at[k].first) < 0.01 && std::fabs(r.y - at[k].second) < 0.01) { one = &r; ++n; }
            if (n == 1) { one->latched = true; bound[k] = 1; }
        }
        resolveUnknown();
        return bound;
    }

    void setFed(const std::vector<int>& idx) { for (int i : idx) if (i >= 0 && (size_t)i < spawnCams.size()) rel[spawnCams[(size_t)i].rel].fed = true; resolveUnknown(); }
    std::map<int, float> gfirst;
    std::map<int, float> gfirstX;
    std::set<int> parented, movedByTrigger;
    int groupWhy(int g) const { return g <= 0 ? 4 : !gfirst.count(g) ? 1 : movedByTrigger.count(g) ? 2 : parented.count(g) ? 3 : 0; }
    std::set<int> toggled;
    std::set<int> moved;
    double levelMaxX = 0.0;

    bool floorByHeader = false;

    static bool jumped(const CamState& s, double x) { return s.lastX > -1e17 && std::fabs(x - s.lastX) > 20.0; }
    bool floorOffByHeader = false;
    float leftEdge(float cand) const { return (g_camFloorGd && !floorByHeader && !(g_camFloorFresh && !floorOffByHeader)) ? cand : std::max(15.0f, cand); }

    bool load(const std::string& path) {
        levelMaxX = 0.0; fedTrigs.clear(); spawnCams.clear(); rel.clear(); trigs.clear(); chanArr.clear(); chIdx.clear(); chanOverflow = false; unknownMinX = 1e18; unknownYMinX = 1e18; unknownStaticMinX = 1e18; opaqueActivator = false; actNamed.clear(); touchZooms.clear(); gfirst.clear(); gfirstX.clear(); moved.clear(); toggled.clear(); parented.clear(); movedByTrigger.clear();
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        std::stringstream ss; ss << f.rdbuf();
        const std::string raw = ss.str();
        size_t p = raw.find(';');
        {
            bool k23 = false, k24 = false;
            std::stringstream hs(raw.substr(0, p));
            std::string key, val;
            while (std::getline(hs, key, ',') && std::getline(hs, val, ',')) {
                if (key == "kA23") k23 = val == "1";
                else if (key == "kA24") k24 = val == "1";
            }
            floorByHeader = k23 && !k24;
            floorOffByHeader = k24;
        }
        int ord = 0;
        while (p != std::string::npos) {
            const size_t q = raw.find(';', p + 1);
            const std::string obj = raw.substr(p + 1, q == std::string::npos ? std::string::npos : q - p - 1);
            ++ord;
            parseObject(obj, ord - 1);
            p = q;
        }
        if (g_camStaticNoTarget) trigs.erase(std::remove_if(trigs.begin(), trigs.end(), [&](const CamTrig& t) { return t.id == 1914 && t.grp == 0 && !gfirstX.count(t.tgt); }), trigs.end());
        std::stable_sort(trigs.begin(), trigs.end(), [](const CamTrig& a, const CamTrig& b) { return a.x != b.x ? a.x < b.x : a.ord < b.ord; });

        buildChannels();
        resolveUnknown();
        loaded = true;
        return true;
    }

    bool groupY(int g, float* y) const {
        if (g <= 0) return false;
        const auto it = gfirst.find(g);
        if (it == gfirst.end() || moved.count(g)) return false;
        *y = it->second + 90.0f; return true;
    }

    bool groupX(int g, float* x) const {
        if (g <= 0) return false;
        const auto it = gfirstX.find(g);
        if (it == gfirstX.end() || moved.count(g)) return false;
        *x = it->second; return true;
    }
    bool groupYKnownNow(const CamState& s) const { return s.yev.tgtKnown; }
    static int substeps(float tw) { return std::max(1, (int)std::floor(4.0f / std::min(tw, 1.0f) + 0.5f)); }

    void applyTrig(CamState& s, const CamTrig& t, long long n, float centre, bool& yev) const {
        if (t.id == 2900) { if (t.swarm && t.swch >= 0) { const int di = denseOf(t.swch); if (di >= 0) { s.active = di; if ((unsigned)(t.dir - 2) < 2u) s.revMask |= 1u << di; else s.revMask &= ~(1u << di); } } if (!t.chanOnly) s.vertical = t.dir == 1 || t.dir == 2; return; }
        if (t.id == 1913) { s.zoom.start(t.to, t.dur, t.ease, t.rate); s.zoomY.start(t.to, t.dur, t.ease, t.rate); if (s.zoomUnk) s.zoomClr = t.x > (double)s.zoomHold; }
        else if (t.id == 1916) { if (t.mode != 2) s.offX.start(t.offX, t.dur, t.ease, t.rate); if (t.mode != 1) s.offY.start(t.offY, t.dur, t.ease, t.rate); }
        else if (t.id == 1935) s.tw = t.tw;
        else if (t.id == 2062) { if (t.mode == 1 || t.mode == 2) { s.edgeX[t.mode] = t.grp != 0; s.edgeG[t.mode] = t.grp; } else if (t.mode == 3) s.edgeTGrp = t.grp; else if (t.mode == 4) s.edgeBGrp = t.grp; }
        else if (t.id == 1914) {
            if (t.grp != 0) { if (!(g_camExitAxis && t.mode == 2)) { if (s.staticX) s.exitUntil = n + (long long)std::ceil((double)t.dur * 60.0 * (double)substeps(s.tw)) + 2; s.staticX = false; } if (t.mode != 1) s.staticY = false; }
            else {
                if (t.mode != 2) {
                    s.staticX = true;

                    s.xev.n = n; s.xev.tgt = t.tgt; s.xev.follow = t.follow; s.xev.bez = t.bez; s.xev.dur = t.dur; s.xev.speed = t.speed; s.xev.ease = t.ease; s.xev.easeRate = t.rate; s.xev.bz = t.bz;
                    float tx = 0.0f; s.xev.tgtKnown = !t.bez && s.tw == 1.0f && centre > -1e29f && groupX(t.tgt, &tx); s.xev.tgtY = tx;
                    s.xev.liveWait = false; s.xev.startC = centre;

                    s.xev.liveFollow = !s.xev.tgtKnown && t.follow && !t.bez && t.speed == 1.0f && s.tw == 1.0f && t.tgt > 0 && gfirstX.count(t.tgt) && !parented.count(t.tgt);
                    s.xev.startOk = centre > -1e29f; s.xev.cur = centre; s.xev.tprev = 0.0f;
                }
                if (t.mode != 1) { s.staticY = true; s.yev.n = n; s.yev.tgt = t.tgt; s.yev.follow = t.follow; s.yev.bez = t.bez; s.yev.dur = t.dur; s.yev.speed = t.speed; s.yev.ease = t.ease; s.yev.easeRate = t.rate; s.yev.bz = t.bz; s.yev.tgtKnown = groupY(t.tgt, &s.yev.tgtY); s.yev.liveWait = !s.yev.tgtKnown && t.tgt > 0 && gfirst.count(t.tgt) && !parented.count(t.tgt); s.yev.liveFollow = !s.yev.tgtKnown && t.follow && !t.bez && t.speed == 1.0f && s.tw == 1.0f && t.tgt > 0 && gfirst.count(t.tgt) && !parented.count(t.tgt); yev = true; }
            }
        }
    }

    void fed(CamState& s, int i) const {
        if (i < 0 || (size_t)i >= fedTrigs.size()) return;
        if (s.nPend >= CamState::kMaxFed) { s.fedLost = true; return; }
        s.pend[s.nPend++] = (int16_t)i;
    }
    void applyFed(CamState& s) const {
        const float sec = 1.0f / (60.0f * (float)substeps(s.tw));
        auto from = [](Chan& c) { c.v = c.prev; };
        bool z = false, ox = false, oy = false;
        for (int k = 0; k < s.nPend; ++k) {
            const CamTrig& t = fedTrigs[(size_t)s.pend[k]];
            bool yev = false;
            if (t.yUnk) s.yUnk = true;
            if (t.id == 1913) { if (!z) { from(s.zoom); from(s.zoomY); z = true; } s.zoomClr = false; }
            if (t.id == 1916) { if (t.mode != 2 && !ox) { from(s.offX); ox = true; } if (t.mode != 1 && !oy) { from(s.offY); oy = true; } }
            const bool clr = s.zoomClr;
            applyTrig(s, t, s.n - 1, s.cenXPrev, yev);
            s.zoomClr = clr;
        }
        if (z) { s.zoom.step(sec); s.zoomY.step(sec); }
        if (ox) s.offX.step(sec);
        if (oy) s.offY.step(sec);
        s.nPend = 0;
    }

    float step(CamState& s, double x, float* zoomOut = nullptr, CamYTick* yOut = nullptr, double crossX = std::nan(""), double crossY = std::nan(""), const CamLive* live = nullptr, bool touched = false) const {
        s.runMax = std::max(s.runMax, x);
        if (s.nPend) applyFed(s);

        if (s.yev.liveWait) { if (live && live->ok && live->g == s.yev.tgt && s.n == s.yev.n + 1) { s.yev.tgtY = live->y + 90.0f; s.yev.tgtKnown = true; } s.yev.liveWait = false; }
        bool yev = false;
        const double rx = std::isnan(crossX) ? x : crossX;
        for (const TouchZoom& z : touchZooms) if (x >= z.lo && x <= z.hi) { s.zoomUnk = true; s.zoomClr = false; s.zoomHold = std::max(s.zoomHold, (float)z.hi); }

        for (;;) {
            if (s.active < 0 || (size_t)s.active >= chanArr.size()) break;
            const std::vector<size_t>& arr = chanArr[(size_t)s.active];
            uint32_t& cu = s.cur[(size_t)s.active];
            if (cu >= arr.size()) break;
            const CamTrig& t = trigs[arr[cu]];
            const bool rv = ((s.revMask >> s.active) & 1u) != 0;
            if (s.vertical && std::isnan(crossY)) { s.vertUnk = true; break; }
            const double ref = s.vertical ? crossY : rx, at = s.vertical ? t.y : t.x;
            if (rv ? (at < ref) : (ref < at)) break;
            ++cu;
            if (t.yUnk) s.yUnk = true;
            applyTrig(s, t, s.n, s.cenX, yev);
        }
        const int N = substeps(s.tw);
        const float sec = 1.0f / (60.0f * (float)N);
        const float z = s.zoom.step(sec), ox = s.offX.step(sec);

        float zy = s.zoomY.v, oy = s.offY.v; if (s.n > 0) { zy = s.zoomY.step(sec); oy = s.offY.step(sec); } else { s.zoomY.prev = zy; s.offY.prev = oy; }
        if (s.zoomUnk && s.zoomClr && !s.zoom.on && !s.zoomY.on) { s.zoomUnk = false; s.zoomClr = false; }
        if (zoomOut) *zoomOut = z;
        if (yOut) { yOut->zoom = zy; yOut->offY = oy; yOut->tw = s.tw; yOut->staticY = s.staticY; yOut->edgeTGrp = s.edgeTGrp; yOut->edgeBGrp = s.edgeBGrp; yOut->yev = yev; yOut->st = s.yev; yOut->k = s.n - s.yev.n + 1; yOut->unkCam = unknownStaticMinX <= s.runMax || s.vertUnk || s.yUnk || s.touchLatch || touched; yOut->unkOff = (useUnknown && (unknownYMinX <= s.runMax || s.zoomUnk)) || s.vertUnk || s.touchLatch || touched; }
        const float xf = (float)x;
        const float base = (xf - 284.5f / z) + 75.0f / z;
        float cand = base + ox;

        bool staticXKnown = false;
        if (s.staticX && s.xev.tgtKnown && s.tw == 1.0f) {
            CamYTween xTween;
            xTween.follow = s.xev.follow; xTween.bezier = false; xTween.dur = s.xev.dur; xTween.speed = s.xev.speed; xTween.ease = s.xev.ease; xTween.easeRate = s.xev.easeRate;
            float rr = 1.0f;
            const float P = camYStaticPointAt(xTween, s.xev.startC, s.n - s.xev.n + 1, s.xev.tgtY, &rr);
            cand = P - 284.5f / z + ox; staticXKnown = true;
        }
        s.liveNeed = s.staticX && !staticXKnown && s.xev.liveFollow && s.tw == 1.0f; s.liveHalf = 284.5f / z; s.liveOff = ox;
        s.liveYNeed = s.staticY && s.yev.liveFollow && s.tw == 1.0f; s.cenYOk = false;

        bool edgeUnk = false;
        for (int m = 1; m <= 2; ++m) {
            if (!s.edgeX[m]) continue;
            float ex = 0.0f;
            if (!groupX(s.edgeG[m], &ex)) { edgeUnk = true; continue; }
            if (m == 1) { if (cand < ex) cand = ex; }
            else if (cand > ex - 569.0f / z - 60.0f) edgeUnk = true;
        }
        ++s.n;
        const bool endZone = levelMaxX > 0.0 && (double)cand > levelMaxX - 569.0 / (double)z - 60.0;

        if (jumped(s, x)) s.tpUntil = s.n + 400;
        s.lastX = x;
        const bool behind = x < s.runMax - 1.0;
        const bool unk = (useUnknown && (unknownMinX <= s.runMax || s.zoomUnk)) || s.fedLost || s.touchLatch || touched;
        s.liveOther = edgeUnk || s.edgeX[1] || s.edgeX[2] || s.n <= s.exitUntil || behind || s.n <= s.tpUntil || unk || s.vertUnk;
        s.uncertain = (s.staticX && !staticXKnown) || edgeUnk || s.n <= s.exitUntil || endZone || behind || s.n <= s.tpUntil || unk || s.vertUnk;
        const float leftOut = leftEdge(cand);
        s.cenXPrev = s.cenX;
        s.cenX = s.uncertain ? -1e30f : leftOut + 284.5f / z;
        return leftOut;
    }

    bool resolveLive(CamState& s, const CamLive& live, float* leftOut) const {
        const bool needX = s.liveNeed, needY = s.liveYNeed;
        s.liveNeed = false; s.liveYNeed = false;
        bool placed = false;
        if (needX) {
            const bool have = live.okPos && live.pg == s.xev.tgt;
            const double D = (double)s.xev.dur * kTicksPerSecond;
            const float tt = D <= 0.0 ? 1.0f : gdtrig::eased((float)std::min(1.0, (double)(s.n - s.xev.n) / D), s.xev.ease, s.xev.easeRate);
            float P = 0.0f; bool known = false;
            if (!have) s.xev.startOk = false;
            else if (tt >= 1.0f) { P = live.px; known = true; }
            else if (s.xev.startOk) {
                if (tt != s.xev.tprev) s.xev.cur = (live.px - s.xev.cur) / ((1.0f - s.xev.tprev) / (tt - s.xev.tprev)) + s.xev.cur;
                s.xev.tprev = tt; P = s.xev.cur; known = true;
            }
            if (known) {
                const float cand = P - s.liveHalf + s.liveOff, left = leftEdge(cand);
                const bool endZone = levelMaxX > 0.0 && (double)cand > levelMaxX - 2.0 * (double)s.liveHalf - 60.0;
                s.uncertain = s.liveOther || endZone;
                s.cenX = s.uncertain ? -1e30f : left + s.liveHalf;
                if (leftOut) *leftOut = left;
                placed = !s.uncertain;
            }
        }
        if (needY) {
            const bool have = live.okPos && live.pg == s.yev.tgt;
            const double D = (double)s.yev.dur * kTicksPerSecond;
            const float tt = D <= 0.0 ? 1.0f : gdtrig::eased((float)std::min(1.0, (double)(s.n - s.yev.n) / D), s.yev.ease, s.yev.easeRate);
            if (have && tt >= 1.0f && !s.yUnk && !s.vertUnk && !(useUnknown && (unknownYMinX <= s.runMax || s.zoomUnk))) { s.cenY = live.py + 90.0f; s.cenYOk = true; }
        }
        return placed;
    }

private:

    void buildChannels() {
        chIdx.clear();
        auto dense = [&](int ch) { if (ch < 0) return -1; const auto it = chIdx.find(ch); if (it != chIdx.end()) return it->second; const int d = (int)chIdx.size(); chIdx[ch] = d; return d; };
        dense(0);
        for (const CamTrig& t : trigs) { dense(t.chan); if (t.id == 2900 && t.swarm) dense(t.swch); }
        const int nCh = (int)chIdx.size();
        chanArr.assign((size_t)std::max(1, std::min(nCh, CamState::kMaxChan)), std::vector<size_t>());
        if (nCh > CamState::kMaxChan) { chanOverflow = true; return; }
        std::vector<int> dir((size_t)nCh, 4); std::vector<char> have((size_t)nCh, 0);
        std::vector<size_t> byFile(trigs.size()); for (size_t i = 0; i < trigs.size(); ++i) byFile[i] = i;
        std::stable_sort(byFile.begin(), byFile.end(), [&](size_t a, size_t b) { return trigs[a].ord < trigs[b].ord; });
        for (size_t i : byFile) { const CamTrig& t = trigs[i]; if (t.id == 2900 && t.swarm && t.swch >= 0) { const int di = chIdx[t.swch]; if (!have[(size_t)di]) { have[(size_t)di] = 1; dir[(size_t)di] = t.dir; } } }
        for (size_t i = 0; i < trigs.size(); ++i) { const int di = chIdx[trigs[i].chan]; chanArr[(size_t)di].push_back(i); }
        for (int di = 0; di < nCh; ++di) {
            const int d = dir[(size_t)di];
            auto axis = [d](const CamTrig& t) { return d == 1 ? t.y : d == 2 ? -t.y : d == 3 ? -t.x : t.x; };
            std::sort(chanArr[(size_t)di].begin(), chanArr[(size_t)di].end(), [&](size_t a, size_t b) {
                const CamTrig &x = trigs[a], &z = trigs[b];
                if (x.order != z.order) return x.order < z.order;
                const int ka = (int)((float)x.order + (float)axis(x)), kb = (int)((float)z.order + (float)axis(z));
                return ka != kb ? ka < kb : x.ord < z.ord;
            });
        }
    }
    std::map<int, int> chIdx;
    bool chanOverflow = false;
    int denseOf(int ch) const { const auto it = chIdx.find(ch); return it == chIdx.end() ? -1 : it->second; }
    struct Rel { double x = 0.0; bool spawn = false; int target = 0; bool camera = false, isStatic = false, onDeath = false; std::vector<int> groups; double fx = 1e18; bool camY = false; bool tz = false; double reach = 0.0; bool fed = false; bool touch = false; bool rot = false, latched = false; double y = 0.0; };
    std::set<int> actNamed;
    bool opaqueActivator = false;
    std::vector<Rel> rel;
    static std::vector<int> groupsOf(const std::vector<std::pair<int, std::string>>& kv) {
        std::vector<int> g;
        for (const auto& e : kv) if (e.first == 57) { size_t p = 0; while (p < e.second.size()) { size_t q = e.second.find('.', p); if (q == std::string::npos) q = e.second.size(); if (q > p) g.push_back(std::atoi(e.second.substr(p, q - p).c_str())); p = q + 1; } }
        return g;
    }

    void resolveUnknown() {
        for (Rel& r : rel) r.fx = r.spawn ? 1e18 : r.x;
        for (int it = 0; it < 60; ++it) {
            bool ch = false;
            for (Rel& r : rel) {
                if (!r.spawn) continue;
                if (g_camNoGroupSpawn && r.groups.empty() && !r.touch) continue;
                double best = 1e18; bool any = false, sawDeath = false;
                for (const Rel& s : rel) {
                    if (s.camera || s.target == 0) continue;
                    if (std::find(r.groups.begin(), r.groups.end(), s.target) != r.groups.end()) { if (s.onDeath) sawDeath = true; else { any = true; best = std::min(best, s.fx); } }
                }
                for (int g : r.groups) if (actNamed.count(g)) sawDeath = false;

                const double v = any ? best : (sawDeath && !opaqueActivator) ? 1e18 : -1e18;
                if (v < r.fx) { r.fx = v; ch = true; }
            }
            if (!ch) break;
        }
        touchZooms.clear();
        auto bounded = [&](const Rel& r) {
            if (!r.tz || chanOverflow || chanArr.size() != 1) return false;
            for (int g : r.groups) if (moved.count(g)) return false;
            return true;
        };
        for (const Rel& r : rel) if (bounded(r)) touchZooms.push_back({r.x - r.reach, r.x + r.reach});
        unknownMinX = 1e18;
        for (const Rel& r : rel) if (r.camera && !r.fed && !r.latched && !bounded(r)) unknownMinX = std::min(unknownMinX, r.fx);
        unknownYMinX = 1e18;
        for (const Rel& r : rel) if (r.camY && !r.latched && !bounded(r)) unknownYMinX = std::min(unknownYMinX, r.fx);
        unknownStaticMinX = 1e18;
        for (const Rel& r : rel) if (r.isStatic && !r.latched) unknownStaticMinX = std::min(unknownStaticMinX, r.fx);
        if (chanOverflow) { unknownMinX = -1e18; unknownYMinX = -1e18; unknownStaticMinX = -1e18; }
    }
    static std::string parentsOf(const std::vector<std::pair<int, std::string>>& kv) {
        for (const auto& e : kv) if (e.first == 274 && !e.second.empty() && e.second != "0") return e.second;
        return std::string();
    }
    static float fkey(const std::vector<std::pair<int, std::string>>& kv, int key, float d) {
        for (const auto& e : kv) if (e.first == key) { char* end = nullptr; const double v = std::strtod(e.second.c_str(), &end); return end == e.second.c_str() ? d : (float)v; }
        return d;
    }
    void parseObject(const std::string& obj, int ord) {
        std::vector<std::pair<int, std::string>> kv;
        size_t p = 0;
        while (p <= obj.size()) {
            size_t a = obj.find(',', p); if (a == std::string::npos) break;
            size_t b = obj.find(',', a + 1); if (b == std::string::npos) b = obj.size();
            kv.push_back({std::atoi(obj.substr(p, a - p).c_str()), obj.substr(a + 1, b - a - 1)});
            p = b + 1;
        }
        const int id = (int)fkey(kv, 1, 0.0f);
        if (id > 0) levelMaxX = std::max(levelMaxX, (double)fkey(kv, 2, 0.0f) + 340.0);
        for (int g : groupsOf(kv)) if (!gfirst.count(g)) { gfirst[g] = fkey(kv, 3, 0.0f); gfirstX[g] = fkey(kv, 2, 0.0f); if (!parentsOf(kv).empty()) { moved.insert(g); parented.insert(g); } }

        if (id >= 899 && id != 899 && id != 1006 && id != 1007 && id != 1049 && id != 1268 && id != 1611 && id != 1914 && id != 2062 && id != 1913 && id != 1916 && id != 1935) {
            const int a = (int)fkey(kv, 51, 0.0f), b = (int)fkey(kv, 71, 0.0f); if (a > 0) { moved.insert(a); movedByTrigger.insert(a); } if (b > 0) { moved.insert(b); movedByTrigger.insert(b); }
        }
        if (id == 1049) { const int a = (int)fkey(kv, 51, 0.0f); if (a > 0) toggled.insert(a); }
        const bool spawnTrig = fkey(kv, 62, 0.0f) != 0.0f, touchTrig = fkey(kv, 11, 0.0f) != 0.0f;
        if (id == 2068 || id == 3607) opaqueActivator = true;
        if (id == 1812) { Rel r; r.x = (double)fkey(kv, 2, 0.0f); r.spawn = spawnTrig; r.target = (int)fkey(kv, 51, 0.0f); r.camera = false; r.onDeath = true; r.touch = touchTrig; r.groups = groupsOf(kv); rel.push_back(r); return; }
        if (id == 1611 || id == 1811 || id == 1815 || id == 1817 || id == 1912 || id == 3604 || id == 3620 || id == 3640) {
            for (int key : {51, 71}) { const int g = (int)fkey(kv, key, 0.0f); if (g > 0) actNamed.insert(g); }
            return;
        }
        if (id == 1268) {
            Rel r; r.x = (double)fkey(kv, 2, 0.0f); r.spawn = spawnTrig; r.target = (int)fkey(kv, 51, 0.0f); r.camera = false; r.touch = touchTrig; r.groups = groupsOf(kv); rel.push_back(r);
            return;
        }
        if (id != 1913 && id != 1916 && id != 1935 && id != 1914 && id != 2062 && id != 2900) return;
        if (g_camStaticNoTarget && id == 1914 && fkey(kv, 110, 0.0f) == 0.0f && (int)fkey(kv, 71, 0.0f) <= 0) return;
        const double x = (double)fkey(kv, 2, 0.0f);
        const bool xAffects = id == 1913 || id == 1935 || id == 2900 || (id == 1916 && (int)fkey(kv, 101, 0.0f) != 2) || (id == 1914 && ((int)fkey(kv, 101, 0.0f) != 2 || fkey(kv, 110, 0.0f) != 0.0f))
                              || (id == 2062 && ((int)fkey(kv, 164, 0.0f) == 1 || (int)fkey(kv, 164, 0.0f) == 2));
        if (spawnTrig || touchTrig) {
            const bool yAffects = id == 1913 || id == 1914 || id == 1935 || id == 2900 || (id == 1916 && (int)fkey(kv, 101, 0.0f) != 1) || (id == 2062 && ((int)fkey(kv, 164, 0.0f) == 3 || (int)fkey(kv, 164, 0.0f) == 4));
            if (xAffects || yAffects || id == 1914) { Rel r; r.x = x; r.spawn = spawnTrig; r.target = 0; r.camera = xAffects; r.camY = yAffects; r.isStatic = id == 1914; r.touch = touchTrig; r.rot = id == 2900; r.y = (double)fkey(kv, 3, 0.0f) + 90.0; r.groups = groupsOf(kv);
                if (id == 1913 && touchTrig && !spawnTrig && (int)fkey(kv, 170, 0.0f) == 0) {
                    const float sc = std::max(1.0f, std::max(std::fabs(fkey(kv, 32, 1.0f)), std::max(std::fabs(fkey(kv, 128, 1.0f)), std::fabs(fkey(kv, 129, 1.0f)))));
                    r.tz = true; r.reach = 21.25 * (double)sc + 15.0 + 12.0;
                }
                rel.push_back(r);
                if (spawnTrig && !touchTrig && fedTrigs.size() < 30000) { fedTrigs.push_back(makeTrig(kv, id, x, ord)); spawnCams.push_back({id, x, (double)fkey(kv, 3, 0.0f) + 90.0, fkey(kv, 87, 0.0f) != 0.0f, rel.size() - 1}); } }
            return;
        }
        trigs.push_back(makeTrig(kv, id, x, ord));
    }
    static CamTrig makeTrig(const std::vector<std::pair<int, std::string>>& kv, int id, double x, int ord) {
        CamTrig t; t.id = id; t.ord = ord; t.x = x; t.chan = (int)fkey(kv, 170, 0.0f); t.y = (double)fkey(kv, 3, 0.0f) + 90.0; t.groups = groupsOf(kv); t.yUnk = fkey(kv, 115, 0.0f) != 0.0f;
        if (id == 2900) { t.swarm = fkey(kv, 171, 0.0f) != 0.0f; t.chanOnly = fkey(kv, 172, 0.0f) != 0.0f; t.swch = (int)fkey(kv, 173, 0.0f); t.dir = (int)fkey(kv, 167, 0.0f); return t; }
        t.dur = fkey(kv, 10, 0.0f); t.ease = (int)fkey(kv, 30, 0.0f); t.rate = fkey(kv, 85, 0.0f);
        if (id == 2062) { t.mode = (int)fkey(kv, 164, 0.0f); t.grp = (int)fkey(kv, 51, 0.0f); return t; }
        if (id == 1914) {
            t.mode = (int)fkey(kv, 101, 0.0f); t.grp = fkey(kv, 110, 0.0f) != 0.0f ? 1 : 0;
            t.bz = fkey(kv, 454, 0.0f); t.tgt = (int)fkey(kv, 71, 0.0f); t.follow = fkey(kv, 212, 0.0f) != 0.0f; t.bez = fkey(kv, 453, 0.0f) != 0.0f; t.speed = std::max(1.0f, fkey(kv, 213, 1.0f));
            return t;
        }
        t.dur = fkey(kv, 10, 0.0f); t.ease = (int)fkey(kv, 30, 0.0f); t.rate = fkey(kv, 85, 0.0f);
        if (id == 1913) { float to = fkey(kv, 371, 1.0f); to = to <= 0.0f ? 1.0f : std::min(3.0f, std::max(0.4f, to)); t.to = to; }
        else if (id == 1916) { t.mode = (int)fkey(kv, 101, 0.0f); t.offX = fkey(kv, 28, 0.0f); t.offY = fkey(kv, 29, 0.0f); }
        else if (id == 1935) t.tw = fkey(kv, 120, 1.0f);
        return t;
    }
};

}
