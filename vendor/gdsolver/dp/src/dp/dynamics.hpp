#pragma once
#include "dp/tickrate.hpp"
#include "dp/reach.hpp"
#include "dp/e9census.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <unordered_map>
#include "dp/frames.hpp"
#include "dp/game_event.hpp"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <type_traits>
#include <chrono>

namespace dp {

inline bool g_atDiag = false;

inline bool g_unreadDiag = false;
struct UnreadStats { std::atomic<long long> placed[8]{}, unread[8]{}, unexamined[8]{}, lockPlaced{0}, lockUnread{0}, lockUnexamined{0}, calls{0}; };
inline UnreadStats g_udStats;
struct AtDiagStats { std::atomic<long long> n[8]{}, sampledNs[8]{}, sampledN[8]{}; };
inline AtDiagStats g_atdStats;
struct AtDiagScope {
    int& cat; bool on; bool timed = false; std::chrono::steady_clock::time_point t0;
    AtDiagScope(bool enabled, int& c) : cat(c), on(enabled) {
        if (!on) return;
        thread_local unsigned k = 0;
        if ((++k & 15u) == 0) { timed = true; t0 = std::chrono::steady_clock::now(); }
    }
    ~AtDiagScope() {
        if (!on) return;
        g_atdStats.n[cat].fetch_add(1, std::memory_order_relaxed);
        if (timed) {
            g_atdStats.sampledNs[cat].fetch_add((long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(), std::memory_order_relaxed);
            g_atdStats.sampledN[cat].fetch_add(1, std::memory_order_relaxed);
        }
    }
};

struct DynSample { int t; float cx, cy, hw, hh; uint8_t on; float rot = 0.f; uint8_t env = 0; };

struct DynRows {
    using value_type = DynSample;
    using const_iterator = std::vector<DynSample>::const_iterator;
    using iterator = const_iterator;
    DynRows() = default;
    DynRows(std::vector<DynSample> v) : own(std::move(v)) {}
    static DynRows ref(const std::vector<DynSample>& v) { DynRows r; r.shared = &v; return r; }
    DynRows& operator=(std::vector<DynSample> v) { own = std::move(v); shared = nullptr; return *this; }
    const std::vector<DynSample>& rows() const { return shared ? *shared : own; }
    operator const std::vector<DynSample>&() const { return rows(); }
    std::vector<DynSample>& mut() {
        if (shared) { own = *shared; shared = nullptr; }
        return own;
    }
    size_t size() const { return rows().size(); }
    bool empty() const { return rows().empty(); }
    const DynSample& operator[](size_t k) const { return rows()[k]; }
    const DynSample& front() const { return rows().front(); }
    const DynSample& back() const { return rows().back(); }
    const_iterator begin() const { return rows().begin(); }
    const_iterator end() const { return rows().end(); }
    const DynSample* data() const { return rows().data(); }

private:
    const std::vector<DynSample>* shared = nullptr;
    std::vector<DynSample> own;
};

inline std::vector<std::vector<int>> g_touchStops;

struct TrigCtl {
    int uid;
    float dx, dy;

    double durTicks;
    int ease;
    double erate;

    double lockTicks;

    double lockYTicks;

    int mover = 0;
    uint8_t tmode = 0;
    float tdx = 0.f, tdy = 0.f;

    int spawnLag = 0;

    uint8_t orbit = 0;
};

inline std::unordered_map<int, double> g_spawnableX;
inline int spawnLagTicks(double seconds) {
    if (seconds <= 0.0) return 0;
    return std::max(0, (int)std::ceil(seconds * kTicksPerSecond - 1e-9) - 1);
}

inline TouchMask g_recPhase{};

inline double gdEase(int kind, double rate, double u) {
    u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
    const double p = (rate > 0.0) ? rate : 2.0;
    const double kPi = 3.14159265358979;
    auto bounceOut = [](double x) {
        if (x < 1.0 / 2.75) return 7.5625 * x * x;
        if (x < 2.0 / 2.75) { x -= 1.5 / 2.75;   return 7.5625 * x * x + 0.75; }
        if (x < 2.5 / 2.75) { x -= 2.25 / 2.75;  return 7.5625 * x * x + 0.9375; }
        x -= 2.625 / 2.75;
        return 7.5625 * x * x + 0.984375;
    };
    auto elasticOut = [&](double x, double period) {
        if (x <= 0.0 || x >= 1.0) return x;
        return std::pow(2.0, -10.0 * x)
             * std::sin((x - period / 4.0) * kPi * 2.0 / period) + 1.0;
    };
    auto elasticIn = [&](double x, double period) {
        if (x <= 0.0 || x >= 1.0) return x;
        const double y = x - 1.0;
        return -std::pow(2.0, 10.0 * y)
             * std::sin((y - period / 4.0) * kPi * 2.0 / period);
    };
    switch (kind) {
        case 0: return u;
        case 1: {
            const double t = 2.0 * u;
            return t < 1.0 ? 0.5 * std::pow(t, p)
                           : 1.0 - 0.5 * std::pow(2.0 - t, p);
        }
        case 2: return std::pow(u, p);
        case 3: return std::pow(u, 1.0 / p);
        case 4: return u < 0.5 ? elasticIn(2.0 * u, p) * 0.5
                               : elasticOut(2.0 * u - 1.0, p) * 0.5 + 0.5;
        case 5: return elasticIn(u, p);
        case 6: return elasticOut(u, p);
        case 7: return u < 0.5 ? (1.0 - bounceOut(1.0 - 2.0 * u)) * 0.5
                               : bounceOut(2.0 * u - 1.0) * 0.5 + 0.5;
        case 8: return 1.0 - bounceOut(1.0 - u);
        case 9: return bounceOut(u);
        case 10: return u < 0.5
                     ? 0.5 * std::pow(2.0, 10.0 * (2.0 * u - 1.0))
                     : 0.5 * (2.0 - std::pow(2.0, -10.0 * (2.0 * u - 1.0)));

        case 11: return u == 0.0 ? 0.0 : std::pow(2.0, 10.0 * (u - 1.0)) - 0.001;

        case 12: return u >= 1.0 ? 1.0 : 1.0 - std::pow(2.0, -10.0 * u);
        case 13: return -0.5 * (std::cos(kPi * u) - 1.0);
        case 14: return 1.0 - std::cos(u * kPi * 0.5);
        case 15: return std::sin(u * kPi * 0.5);
        case 16: {
            const double o = 1.70158 * 1.525;
            double x = 2.0 * u;
            if (x < 1.0) return 0.5 * (x * x * ((o + 1.0) * x - o));
            x -= 2.0;
            return 0.5 * (x * x * ((o + 1.0) * x + o) + 2.0);
        }
        case 17: { const double o = 1.70158; return u * u * ((o + 1.0) * u - o); }
        case 18: {
            const double o = 1.70158, x = u - 1.0;
            return x * x * ((o + 1.0) * x + o) + 1.0;
        }
        default: return u;
    }
}
inline double instantE(int te, int f) { return (te <= f) ? 0.0 : 1.0; }

inline long long zoomRowsSince(size_t k, double x, double dx, long long t) {
    const long long est = (long long)std::floor((x - g_zoomTrigs[k].cx) / dx + 1e-6);
    if (t < 0 || k >= g_zoomCrossN) return est;
    long long tc = g_zoomCrossT[k].load(std::memory_order_relaxed);
    if (tc == kZoomCrossUnknown) {
        long long want = t - est;

        while (!g_zoomCrossT[k].compare_exchange_weak(tc, want, std::memory_order_relaxed)) {
            if (tc != kZoomCrossUnknown && tc <= want) break;
        }
        tc = g_zoomCrossT[k].load(std::memory_order_relaxed);
    }
    return t - tc;
}

inline double zoomValueAfter(const ZoomTrig& z, double from, long long d) {
    if (z.durTicks <= 0.0) return d >= 0 ? z.target : from;
    const double e = (double)(d + 1);
    if (e <= 0.0) return from;
    if (z.frac) {
        const std::vector<float>& f = *z.frac;
        const float fr = (size_t)e < f.size() ? f[(size_t)e] : f.back();
        const float a = (float)from;
        return (double)(((float)z.target - a) * fr + a);
    }
    if (e >= z.durTicks) return z.target;
    return from + (z.target - from) * gdEase(z.ease, z.rate, e / z.durTicks);
}
inline double camScaleChain(double x, double dx, long long t) {
    size_t m = 0;
    while (m < g_zoomTrigs.size() && g_zoomTrigs[m].cx <= x) ++m;
    if (m == 0) return 1.0;

    thread_local std::vector<long long> n;
    n.clear();
    size_t k = m;
    while (k > 0) {
        --k;
        n.push_back(zoomRowsSince(k, x, dx, t));
        if (n.size() >= 2) {
            const ZoomTrig& z = g_zoomTrigs[k];
            const long long dStart = n[n.size() - 1] - n[n.size() - 2] - 1;
            if (z.durTicks <= 0.0 ? dStart >= 0 : (double)(dStart + 1) >= z.durTicks) break;
        }
    }

    double from = 1.0;
    for (size_t j = 0; j < n.size(); ++j) {
        const size_t idx = k + j;
        const long long nj = n[n.size() - 1 - j];
        if (j + 1 < n.size()) {
            const long long nNext = n[n.size() - 2 - j];
            from = zoomValueAfter(g_zoomTrigs[idx], from, nj - nNext - 1);
        } else {
            from = zoomValueAfter(g_zoomTrigs[idx], from, nj);
        }
    }
    return from;
}
inline double camScaleAt(double x, double dx, long long t) {
    double cur = 1.0;
    if (dx <= 0.0) dx = 1.0;
    return camScaleChain(x, dx, t);
    for (const auto& z : g_zoomTrigs) {
        if (z.cx > x) break;
        if (z.durTicks <= 0.0) { cur = z.target; continue; }
        const double u = (x - z.cx) / (dx * z.durTicks);
        cur = (u >= 1.0) ? z.target
                         : cur + (z.target - cur) * gdEase(z.ease, z.rate, u);
    }
    return cur;
}

inline int recordLag(double dx, double dy, double durTicks, int ease,
                     double erate) {

    if (durTicks <= 0.0 || (std::fabs(dx) < 0.5 && std::fabs(dy) < 0.5))
        return 0;

    for (int n = 0; n <= 240; ++n) {
        const double e = gdEase(ease, erate, (double)n / durTicks);
        if (std::fabs(dx * e) >= 0.05 || std::fabs(dy * e) >= 0.05) return n;
    }
    return 1;
}
inline double recLagCurve(double full, double e) { return std::fabs(full * e); }

inline bool (*g_supplyOnHook)(int uid, int& on) = nullptr;

inline bool (*g_supplyCoversHook)(int uid) = nullptr;
inline bool formulaGoneFor(int uid) { return g_noPlaceFormula && g_supplyCoversHook && uid >= 0 && g_supplyCoversHook(uid); }

struct SupOnMirror {
    std::vector<uint8_t> v;
    std::shared_ptr<void> st;
    SupOnMirror() = default;
    SupOnMirror(const SupOnMirror&) {}
    SupOnMirror& operator=(const SupOnMirror&) { v.clear(); st.reset(); return *this; }
};
inline void (*g_supplyOnSyncHook)(SupOnMirror& m, const std::vector<int>& uids, std::vector<uint32_t>& changed) = nullptr;

inline bool g_supObs = false;
struct SupObsStat {
    long long placed = 0, noRow = 0, sizeLoad = 0, sizeDiff = 0, sizeDiffScaled = 0, sizeScaledMatch = 0, sizeDiffUnscaled = 0, scaledButLoad = 0, outWin = 0, outWinBy[5] = {};
    double maxDiff = 0.0; int maxDiffUid = -1;
};
inline SupObsStat g_supObsStat;

inline uint8_t recOnAt(const std::vector<DynSample>& sm, size_t k, int tt) {
    if (sm[k].on == 0 && sm[k].t == tt && k > 0 && sm[k - 1].on) return 1;
    return sm[k].on;
}

inline uint8_t recOnAtTick(const std::vector<DynSample>& sm, int t) {
    size_t lo = 0, hi = sm.size();
    while (lo + 1 < hi) {
        const size_t mid = (lo + hi) / 2;
        if (sm[mid].t <= t) lo = mid; else hi = mid;
    }
    return recOnAt(sm, lo, t);
}

inline int tailOnAfter(int recEnd, bool onUnshifted, int shiftUsed) {
    return recEnd + (onUnshifted ? 0 : shiftUsed);
}
inline int recLagUpN(int bestN, int lag, double full, double moved, double dur, int ease,
                     double erate) {

    if (bestN != lag || dur <= 0.0) return bestN;
    const double eL = std::fabs(recLagCurve(full, gdEase(ease, erate, (double)lag / dur)) - moved);
    const double eU = std::fabs(recLagCurve(full, gdEase(ease, erate, (double)(lag + 1) / dur)) - moved);
    return (eL > 0.001 && eU < 0.5 * eL) ? lag + 1 : bestN;
}
inline int g_rotLagN = 0;
inline int rotRecordLag(double totalDeg, double durTicks, int ease, double erate) {
    if (durTicks <= 0.0 || std::fabs(totalDeg) < 0.05) return 0;
    for (int n = 1; n <= 240; ++n)
        if (std::fabs(totalDeg * gdEase(ease, erate, (double)n / durTicks)) >= 0.05) return n;
    return 1;
}

template <class A> inline double lockMod(const A& a) { return a.lockModX; }
struct AutoTrig {
    int uid = 0;
    double cx = 0;
    double cy = 0;
    bool chanStatic = false;
    int chan = 0;
    std::vector<TrigCtl> ctl;

    int fireT = -1;

    double fireX = 0;

    int fireSpreadT = 0;

    double lockLastX = 0;
    void lockWrite(double px);
    double lockRead() const;

    double lockModX = 1.0;

    int delay = 1;

    uint8_t toggleRoot = 0;

    struct Tog {
        int uid;
        uint8_t on;
        double delay;
        int grp = 0;
    };
    std::vector<Tog> tog;

    std::vector<int> stopMoves;

    double rotTotal = 0.0, rotDurT = 0.0, rotErate = 2.0;
    int rotEase = 0;
    uint8_t rotLock = 0, rotAngleOk = 0;

    uint8_t offInit = 0;

    uint8_t rotQOnly = 0;
};
inline std::vector<AutoTrig> g_autoTrig;

inline std::vector<std::array<double, 3>> g_xTrackW;

inline std::vector<int> g_xTrackCh;
inline bool g_xTrackChan = false;

inline bool g_autoSpread = false;
struct AutoSpreadOpen { size_t i; long long leadT; size_t behind, of; };
inline std::vector<AutoSpreadOpen> g_autoSpreadOpen;

inline std::vector<double> g_autoRun;
inline void AutoTrig::lockWrite(double px) {
    lockLastX = px;
}
inline double AutoTrig::lockRead() const { return lockLastX; }
struct AutoOwnGuard {
    std::vector<std::pair<size_t, int>> saved;
    AutoOwnGuard() = default;
    AutoOwnGuard(const AutoOwnGuard&) = delete;
    AutoOwnGuard& operator=(const AutoOwnGuard&) = delete;
    ~AutoOwnGuard() {
        for (const auto& p : saved) g_autoTrig[p.first].fireT = p.second;
    }
};
inline long long g_autoOwnT0 = -1;

inline bool g_crossBehindTurn = true;
inline bool crossTurnedBack(const AutoTrig& A, double gx, double gdx, long long t) {
    return g_crossBehindTurn && A.fireT >= 0 && gdx > 0.0 && gx < A.cx && (double)(t - A.fireT) + (A.cx - gx) / gdx > (double)A.fireSpreadT + 2.0;
}
inline void autoOwnApply(AutoOwnGuard& G, double gx, double gdx, long long t) {
    if (!(gdx > 0.0)) return;
    if (g_autoRun.size() != g_autoTrig.size()) {
        g_autoRun.assign(g_autoTrig.size(), 0.0);
        for (size_t i = 0; i < g_autoTrig.size(); ++i)
            for (const TrigCtl& c : g_autoTrig[i].ctl)
                g_autoRun[i] = std::max(g_autoRun[i],
                                        c.durTicks + (double)c.spawnLag + c.lockTicks);
    }
    for (size_t i = 0; i < g_autoTrig.size(); ++i) {
        AutoTrig& A = g_autoTrig[i];
        if (A.fireT < 0) continue;

        if (g_autoOwnT0 >= 0 && gx < A.cx && (long long)A.fireT <= g_autoOwnT0)
            continue;
        if (crossTurnedBack(A, gx, gdx, t)) continue;
        int own = -1;
        if (gx >= A.cx) {
            const long long k = (long long)std::floor((gx - A.cx) / gdx);
            own = std::min((int)(t - 1 - k) + A.delay, A.fireT + A.fireSpreadT);
            if (own <= A.fireT) continue;
            if ((double)(t - own) > g_autoRun[i] + 2.0) continue;
        }
        if (g_trigDbgT >= 0 && t == g_trigDbgT)
            std::printf("autoown t=%lld gx=%.1f gdx=%.3f trig=%zu cx=%.1f fireT %d -> %d spread=%d run=%.0f\n",
                        t, gx, gdx, i, A.cx, A.fireT, own, A.fireSpreadT, g_autoRun[i]);
        G.saved.push_back({i, A.fireT});
        A.fireT = own;
    }
}

inline std::vector<std::vector<int>> g_autoStopBy;

inline int autoStopT(int k) {
    int st = 1 << 30;
    if (k < 0 || (size_t)k >= g_autoStopBy.size()) return st;
    for (const int s : g_autoStopBy[(size_t)k]) {
        const int f = g_autoTrig[(size_t)s].fireT;
        if (f >= 0) st = std::min(st, f);
    }
    return st;
}

struct AutoDisarm {
    int box;
    uint8_t on;
    double delay;
};
inline std::vector<std::vector<AutoDisarm>> g_autoDisarm;

struct FireReadSet {
    std::atomic<uint64_t> box[(kTouchBits + 63) / 64];
    std::atomic<bool> scalar{false};
    std::atomic<bool> all{false};
    bool everyObject = false;
    FireReadSet() { clear(); }
    void clear() { for (auto& w : box) w.store(0, std::memory_order_relaxed); scalar.store(false, std::memory_order_relaxed); all.store(false, std::memory_order_relaxed); everyObject = false; }
    void mark(size_t b) {
        if (b >= (size_t)kTouchBits) return;
        std::atomic<uint64_t>& w = box[b >> 6];
        const uint64_t bit = 1ull << (b & 63);
        if (!(w.load(std::memory_order_relaxed) & bit)) w.fetch_or(bit, std::memory_order_relaxed);
    }
    void markScalar() { if (!scalar.load(std::memory_order_relaxed)) scalar.store(true, std::memory_order_relaxed); }
    bool test(size_t b) const { return (box[b >> 6].load(std::memory_order_relaxed) >> (b & 63)) & 1; }
    int count() const { int n = 0; for (int b = 0; b < kTouchBits; ++b) n += test((size_t)b) ? 1 : 0; return n; }
};
struct FireTicks {
    const uint16_t* p = nullptr;
    FireReadSet* sink = nullptr;
    FireTicks() = default;
    FireTicks(const uint16_t* q, FireReadSet* s = nullptr) : p(q), sink(s) {}
    explicit operator bool() const { return p != nullptr; }
    uint16_t operator[](size_t b) const { if (sink) sink->mark(b); return p[b]; }
};
struct FireHi {
    int v = -1;
    FireReadSet* sink = nullptr;
    operator int() const { if (sink) sink->markScalar(); return v; }
};

inline bool autoDisarmed(int k, TouchMask mask, FireTicks fireB) {
    const bool offInit = k >= 0 && (size_t)k < g_autoTrig.size() && g_autoTrig[(size_t)k].offInit;
    if (!fireB || k < 0 || (size_t)k >= g_autoDisarm.size() || g_autoDisarm[(size_t)k].empty()) return offInit;
    const AutoTrig& A = g_autoTrig[(size_t)k];
    if (A.fireT < 0) return false;
    const double cross = (double)(A.fireT - A.delay);
    double best = -1e300;
    uint8_t on = offInit ? 0 : 1;
    for (const AutoDisarm& d : g_autoDisarm[(size_t)k]) {
        if (d.box < 0 || d.box >= kTouchBits || !(mask & touchBit(d.box))) continue;
        const double te = (double)fireB[d.box] + d.delay;
        if (te > cross || te < best) continue;
        best = te;
        on = d.on;
    }
    return on == 0;
}

inline int autoFireT(int k, TouchMask mask, FireTicks fireB) {
    const AutoTrig& A = g_autoTrig[(size_t)k];
    if (A.fireT < 0 || !A.offInit) return A.fireT;
    return autoDisarmed(k, mask, fireB) ? -1 : A.fireT;
}

struct OnEvent {
    int box = -1;
    int at = -1;
    uint8_t on = 1;
    double delay = 0.0;
    int autoIdx = -1;
    int grp = -1;
};

inline double offAfterLag(const OnEvent& e) {
    return (e.autoIdx >= 0 && e.on == 0) ? 1.0 : 0.0;
}

inline bool resolveOn(bool init, const OnEvent* ev, size_t n, TouchMask mask,
                      FireTicks fireB, int t) {
    bool on = init;
    double best = -1e300;
    for (size_t k = 0; k < n; ++k) {
        const OnEvent& e = ev[k];
        double f;
        if (e.box >= 0) {
            if (e.box >= kTouchBits || !fireB || !(mask & touchBit(e.box))) continue;
            f = fireB[e.box];
        } else if (e.autoIdx >= 0) {
            if ((size_t)e.autoIdx >= g_autoTrig.size()) continue;
            const int ft = g_autoTrig[(size_t)e.autoIdx].fireT;
            if (ft < 0) continue;
            if (autoDisarmed(e.autoIdx, mask, fireB)) continue;
            f = ft;
        } else {
            if (e.at < 0) continue;
            f = e.at;
        }
        const double te = f + e.delay + offAfterLag(e);
        if (te > t || te < best) continue;
        best = te;
        on = e.on != 0;
    }
    return on;
}

inline bool resolveOnAfter(bool init, int after, const OnEvent* ev, size_t n, TouchMask mask,
                           FireTicks fireB, int t) {
    bool on = init;
    double best = -1e300;
    for (size_t k = 0; k < n; ++k) {
        const OnEvent& e = ev[k];
        double f;
        if (e.box >= 0) {
            if (e.box >= kTouchBits || !fireB || !(mask & touchBit(e.box))) continue;
            f = fireB[e.box];
        } else if (e.autoIdx >= 0) {
            if ((size_t)e.autoIdx >= g_autoTrig.size()) continue;
            const int ft = g_autoTrig[(size_t)e.autoIdx].fireT;
            if (ft < 0) continue;
            if (autoDisarmed(e.autoIdx, mask, fireB)) continue;
            f = ft;
        } else {
            if (e.at < 0) continue;
            f = e.at;
        }
        const double te = f + e.delay + offAfterLag(e);
        if (te <= (double)after || te > t || te < best) continue;
        best = te;
        on = e.on != 0;
    }
    return on;
}

inline bool resolveOnGroups(const OnEvent* ev, size_t n, TouchMask mask, FireTicks fireB, int t) {
    struct G { int grp; double best; uint8_t on; };
    G gs[16];
    size_t ng = 0;
    for (size_t k = 0; k < n; ++k) {
        const OnEvent& e = ev[k];
        double f;
        if (e.box >= 0) {
            if (e.box >= kTouchBits || !fireB || !(mask & touchBit(e.box))) continue;
            f = fireB[e.box];
        } else if (e.autoIdx >= 0) {
            if ((size_t)e.autoIdx >= g_autoTrig.size()) continue;
            const int ft = g_autoTrig[(size_t)e.autoIdx].fireT;
            if (ft < 0) continue;
            if (autoDisarmed(e.autoIdx, mask, fireB)) continue;
            f = ft;
        } else {
            if (e.at < 0) continue;
            f = e.at;
        }
        const double te = f + e.delay + offAfterLag(e);
        if (te > t) continue;
        const int key = e.grp >= 0 ? e.grp : -2 - (int)k;
        size_t j = 0;
        while (j < ng && gs[j].grp != key) ++j;
        if (j == ng) {
            if (ng == 16) continue;
            gs[ng++] = {key, -1e300, 1};
        }
        if (te < gs[j].best) continue;
        gs[j].best = te;
        gs[j].on = e.on;
    }
    for (size_t j = 0; j < ng; ++j)
        if (!gs[j].on) return false;
    return true;
}

inline std::unordered_map<int, std::vector<OnEvent>> autoOnEvents(
        const std::vector<AutoTrig>& autos) {
    std::unordered_map<int, std::vector<OnEvent>> out;
    for (size_t a = 0; a < autos.size(); ++a)
        for (const AutoTrig::Tog& g : autos[a].tog) {
            OnEvent ev;
            ev.autoIdx = (int)a;
            ev.on = g.on;
            ev.delay = g.delay;
            ev.grp = g.grp;
            out[g.uid].push_back(ev);
        }
    return out;
}

inline float g_touchBoxU[kTouchBits] = {};

inline bool g_keyCensus = false;
inline std::array<std::atomic<long long>, kTouchBits> g_keyCount{};

inline std::array<int, kTouchBits> g_touchFireT = [] {
    std::array<int, kTouchBits> a{};
    a.fill(-1);
    return a;
}();

inline std::array<char, kTouchBits> g_touchFireEntryOnly{};

inline bool g_recProvGiven = false;
inline long long g_recProvRec = -1, g_recProvAnchor = -1, g_recProvReach = -1;
inline bool formulaRecProvOk(long long t) {
    return g_recProvGiven && g_recProvRec >= 0 && g_recProvRec == g_recProvAnchor && t <= g_recProvReach;
}
inline std::array<int, kTouchBits> g_touchRecEntry = [] {
    std::array<int, kTouchBits> a{};
    a.fill(-1);
    return a;
}();

inline bool g_recTouchEnteredGiven = false;
inline std::unordered_map<int, int> g_recTouchEnteredT;
inline std::array<int, kTouchBits> g_recOwnEntry = [] {
    std::array<int, kTouchBits> a{};
    a.fill(-1);
    return a;
}();

inline std::atomic<long long> g_formulaRecHit{0}, g_formulaRecMiss{0};

inline std::unordered_set<int> g_rotated;

struct RotSpec {
    int trigUid = 0;
    int centreUid = 0;
    double total = 0.0;
    double durT = 0.0;
    int ease = 0;
    double erate = 2.0;
    int lockrot = 0;

    int anchor = -1;
    int centreIdx = -1;
    float relX = 0.f, relY = 0.f;
};
inline std::unordered_map<int, RotSpec> g_rotSpec;
struct RotTailPart {
    int trigUid = 0;
    int centreUid = 0;
    double total = 0.0, durT = 0.0, erate = 2.0;
    int ease = 0;
    uint8_t lock = 0;
    double trigCx = 0.0;
};
inline std::unordered_map<int, std::vector<RotTailPart>> g_rotTailParts;
inline int g_rotTailN = 0;
inline std::vector<std::pair<int, double>> g_xTrack;

inline std::vector<int8_t> g_xTrackBtn, g_xTrackMode;
inline std::vector<int8_t> g_xTrackBtn2;
inline std::vector<std::pair<float, uint8_t>> g_xTrackRot;

inline std::string g_xTrackWalkPath;

inline std::vector<std::array<double, 4>> g_camRows;
inline bool g_camFromFile = false;
inline std::vector<std::array<double, 4>> g_camXtrackRaw;

inline void buildCamRows() {
    g_camRows.clear();
    double xm = -1e18;
    for (const auto& r : g_camXtrackRaw) {
        xm = std::max(xm, r[0]);
        g_camRows.push_back({xm, r[1] - r[0], r[2]});
    }
}
inline constexpr double kAreaArmTol = 1.0;
struct AreaAct {
    int uid = -1, id = 0, target = 0, special = 0, dirType = 0, eInType = 0, eInBuf = -3;
    double cx = 0, len = 0, off = 0, modFront = 1, modBack = 1, deadzone = 0, moveX = 0, moveY = 0, eInRate = 2;
    bool xy = false, inbound = false;

    double moveDist = 0, angle = 0, scaleX = 1, scaleY = 1, rot = 0;

    bool screen = false;
    double fx = 0.5;
};

inline bool g_areaAdd = true;

inline double areaCentreX(const AreaAct& a, double px, int ) {
    if (!a.screen || g_camRows.empty()) return px;
    size_t k = (size_t)(std::lower_bound(g_camRows.begin(), g_camRows.end(), px,
                                         [](const std::array<double, 4>& r, double b) { return r[0] < b; }) - g_camRows.begin());
    if (k >= g_camRows.size()) k = g_camRows.size() - 1;
    return px + g_camRows[k][1] + a.fx * g_camRows[k][2];
}
inline std::vector<AreaAct> g_areas;

inline double areaEase(const AreaAct& a, double u) {
    if (a.eInBuf == -1 || (a.eInBuf == -3 && a.eInType == 0)) return u;
    if (a.eInBuf == -2) return gdEase(a.eInType, a.eInRate, u);
    const float uf = (float)u;
    const int k = (int)(uf * 100.0f);
    if (k >= 100) return gdEase(a.eInType, a.eInRate, 1.0);
    const double lo = gdEase(a.eInType, a.eInRate, k / 100.0), hi = gdEase(a.eInType, a.eInRate, (k + 1) / 100.0);
    return (double)(uf - (float)k * 0.01f) * (hi - lo) * 100.0 + lo;
}

inline float areaValue(const AreaAct& a, double bx, double px) {
    const float s0 = (float)(bx - (px + a.off));
    const float s = s0 * (0.f <= s0 ? (float)a.modBack : (float)a.modFront);
    const float x = s / (float)(int)a.len;
    const float dz = (float)a.deadzone;
    float r = dz == 0.f ? x : (x - dz) / (1.f - dz);
    r = r > 1.f ? 1.f : (r < 0.f ? 0.f : r);
    return a.inbound ? 1.f - r : r;
}
inline bool areaDisp(const AreaAct& a, double bx, double px, double& dx, double& dy) {
    if (a.id != 3006) return false;
    const float u = areaValue(a, bx, px);
    if (!(u < 1.f)) return false;
    const double k = 1.0 - areaEase(a, (double)u);
    if (a.xy) {
        dx = k * a.moveX;
        dy = k * a.moveY;
    } else {
        const float ang = ((float)a.angle - 90.f) * 0.017453292f;
        const float t = (float)k * (float)a.moveDist;
        dx = (double)(t * std::cos(ang));
        dy = (double)(t * std::sin(ang));
    }
    return true;
}

inline bool areaScaleRot(const AreaAct& a, double bx, double px, double& fx, double& fy, double& dr) {
    if (a.id != 3008 && a.id != 3007) return false;
    const float u = areaValue(a, bx, px);
    if (!(u < 1.f)) return false;
    const double k = 1.0 - areaEase(a, (double)u);
    if (a.id == 3008) {
        fx = (a.scaleX - 1.0) * k + 1.0;
        fy = (a.scaleY - 1.0) * k + 1.0;
    } else {
        dr = k * a.rot;
    }
    return true;
}

struct AreaPose {
    double cx = 0, cy = 0, hw = 0, hh = 0, rot = 0;
    bool sized = false;
};
inline AreaPose areaPoseOf(const std::vector<int>& acts, double bx, double by, double ha, double hb, double r0,
                           double px, int tick) {
    AreaPose p;
    p.cx = bx;
    p.cy = by;
    double sx = 1.0, sy = 1.0, dr = 0.0;
    for (const int k : acts) {
        const AreaAct& a = g_areas[(size_t)k];
        if (a.id == 3007 || a.id == 3008) p.sized = true;
        if (px < a.cx) continue;
        const double cpx = areaCentreX(a, px, tick);
        double dx = 0.0, dy = 0.0, fx = 1.0, fy = 1.0, r = 0.0;
        if (areaDisp(a, bx, cpx, dx, dy)) { p.cx += dx; p.cy += dy; }
        if (areaScaleRot(a, bx, cpx, fx, fy, r)) { sx *= fx; sy *= fy; dr += r; }
    }
    p.rot = r0 + dr;
    if (p.sized) {
        const double th = p.rot * (3.14159265358979 / 180.0);
        const double c = std::fabs(std::cos(th)), s = std::fabs(std::sin(th));
        const double w = ha * sx, h = hb * sy;
        p.hw = w * c + h * s;
        p.hh = w * s + h * c;
    }
    return p;
}
inline int g_recEndTailN = 0, g_recEndTailTried = 0, g_recEndTailOnN = 0;
inline constexpr int kRecEndTailTicks = 4000;
inline constexpr int kRecEndTailCheck = 120;
inline constexpr double kRecEndTailTol = 0.5, kRecEndTailRotTol = 0.2, kRecEndTailOff = 4.0;

inline bool g_rotCheck = false;

inline void rotStep(float& x, float& y, double cxPrev, double cyPrev,
                    double cxNow, double cyNow, double dTheta) {
    const double c = std::cos(dTheta), s = std::sin(dTheta);
    const double rx = (double)x - cxPrev, ry = (double)y - cyPrev;
    x = (float)(cxPrev + c * rx - s * ry + (cxNow - cxPrev));
    y = (float)(cyPrev + s * rx + c * ry + (cyNow - cyPrev));
}

inline bool g_trigRaw = false;

inline double xRefAt(int t) {
    const auto& v = g_xTrack;
    if (v.empty()) return 0.0;
    const size_t n = v.size();
    if (t <= v.front().first) {
        if (n < 2 || v[1].first <= v[0].first) return v[0].second;
        return v[0].second - (v[1].second - v[0].second) / (v[1].first - v[0].first) * (v[0].first - t);
    }
    if (t >= v.back().first) {
        if (n < 2 || v[n - 1].first <= v[n - 2].first) return v[n - 1].second;
        return v[n - 1].second
               + (v[n - 1].second - v[n - 2].second) / (v[n - 1].first - v[n - 2].first) * (t - v[n - 1].first);
    }
    const auto it = std::lower_bound(v.begin(), v.end(), t,
                                     [](const std::pair<int, double>& a, int b) { return a.first < b; });
    if (it->first == t) return it->second;
    const auto& a = *(it - 1);
    return a.second + (it->second - a.second) * (double)(t - a.first) / (double)(it->first - a.first);
}

inline int xRefCross(double cx) {
    const auto& v = g_xTrack;
    if (v.empty()) return -1;
    for (size_t k = 0; k < v.size(); ++k)
        if (v[k].second >= cx) {
            if (k == 0) return v[0].first;

            const auto& a = v[k - 1];
            for (int t = a.first + 1; t <= v[k].first; ++t)
                if (xRefAt(t) >= cx) return t;
            return v[k].first;
        }
    const size_t n = v.size();
    if (n < 2) return -1;
    const double step = (v[n - 1].second - v[n - 2].second) / (double)(v[n - 1].first - v[n - 2].first);
    if (!(step > 0.0)) return -1;
    return v[n - 1].first + (int)std::ceil((cx - v[n - 1].second) / step - 1e-9);
}
inline int g_recLeadsN = 0;
inline int g_recLeadsPast = 0;
inline int g_touchRecLeadsN = 0;
inline int g_recAnchorXN = 0;

inline bool g_lagFitDbg = false;

inline bool g_touchEnteredGiven = false;
inline std::unordered_set<int> g_touchEntered;

inline std::unordered_map<int, int> g_touchEnteredT;

inline std::vector<std::pair<int, long long>> g_evPre;

inline std::vector<std::pair<int, long long>> g_evRaised;
inline bool g_evRaisedGiven = false;
inline long long g_evPreAnchor = std::numeric_limits<long long>::max();

inline bool g_recTouchGiven = false;

inline bool g_touchRetimeMixed = false;

inline std::atomic<long long> g_mixedEvals{0};
struct MixedStat { long long shifted = 0; int firstT = 0, gap = 0; };
inline std::mutex g_mixedMu;
inline std::map<int, MixedStat> g_mixedStat;
inline bool g_mixedPrinted = false;
inline std::string mixedSummary() {
    std::lock_guard<std::mutex> lk(g_mixedMu);
    long long shifted = 0;
    for (const auto& kv : g_mixedStat) shifted += kv.second.shifted;
    std::string s = std::to_string((long long)g_mixedEvals.load()) + " placements of an object it can act on, " + std::to_string(shifted) + " read on a moved clock, " + std::to_string(g_mixedStat.size()) + " object(s)";
    int shown = 0;
    for (const auto& kv : g_mixedStat) {
        if (shown++ >= 40) break;
        char b[96];
        std::snprintf(b, sizeof b, " %d:%lld@%d/%+d", kv.first, kv.second.shifted, kv.second.firstT, kv.second.gap);
        s += b;
    }
    return s;
}

struct MixedAtExit { MixedAtExit() { std::atexit([] { if (g_touchRetimeMixed && !g_mixedPrinted) std::printf("touchretimemixed: %s\n", mixedSummary().c_str()); }); } };
inline MixedAtExit g_mixedAtExit;
inline std::atomic<long long> g_statHoldRecBoxHits{0};
inline std::unordered_map<int, int> g_recTouch;
inline std::array<int, kTouchBits> g_recTouchBit = [] {
    std::array<int, kTouchBits> a{};
    a.fill(-1);
    return a;
}();

inline bool slamBoxRecorded(const std::array<int, kTouchBits>& rec, int b, int F) {
    return b >= 0 && b < kTouchBits && F >= 0 && rec[(size_t)b] >= 0 && (rec[(size_t)b] == F || (g_touchFireEntryOnly[(size_t)b] && rec[(size_t)b] == F + 2));
}

inline int g_dynDbg = -1;

inline std::FILE* g_geoDumpF = nullptr;
inline long long g_geoT0 = 0, g_geoT1 = -1, g_geoStride = 1;

inline thread_local std::function<void(size_t, const std::function<void(size_t)>&)>
    g_dynParTasks;

inline int g_formulaDriven = 0;

inline long long g_touchRetimeFrom = 0;

inline constexpr int kRecInterpGap = 4;

inline constexpr double kRecEps = 0.05;

inline bool recGapLikeNeighbours(const std::vector<DynSample>& sm, size_t c) {
    if (c == 0 || c + 2 >= sm.size()) return false;
    return sm[c + 1].t - sm[c].t < 2 * std::min(sm[c].t - sm[c - 1].t, sm[c + 2].t - sm[c + 1].t);
}

inline bool recSizeGapOk(const std::vector<DynSample>& sm, size_t c) {
    if (c + 1 >= sm.size()) return false;
    return (sm[c + 1].t - sm[c].t <= kRecInterpGap || recGapLikeNeighbours(sm, c));
}

inline float recSizeLerp(float a, float b, double u) {
    const double d = (double)b - (double)a;
    return std::fabs(d) < kRecEps ? (float)((double)a + d * u) : a;
}

inline bool recStallGap(const std::vector<DynSample>& sm, size_t c) {
    if (c == 0 || c + 2 >= sm.size()) return false;
    const DynSample &p = sm[c - 1], &s = sm[c], &n = sm[c + 1], &q = sm[c + 2];
    const int g = n.t - s.t;

    const int sp = s.t - p.t, sq = q.t - n.t, lim = 2;
    if (g < 2 || sp < 1 || sq < 1 || sp > lim || sq > lim) return false;
    const double ch[3][4] = {{p.cx, s.cx, n.cx, q.cx}, {p.cy, s.cy, n.cy, q.cy},
                             {p.rot, s.rot, n.rot, q.rot}};
    for (const auto& v : ch) {
        const double before = std::fabs(v[1] - v[0]), after = std::fabs(v[3] - v[2]);
        if (before < kRecEps || after < kRecEps) continue;

        return std::fabs(v[2] - v[1]) < (g - 0.5) * 0.5 * (std::min(before / sp, after / sq) * 2.0);
    }
    return false;
}
inline constexpr int kTouchRetimeLat = 2;

inline int g_lockBox = -1;
inline double g_lockTicks = 0.0;
inline int touchStopTick(const TouchMask& mask, FireTicks fireB, int moverUid) {
    int st = 1 << 30;
    if (moverUid == 0 || !fireB) return st;
    const int nb = std::min((int)g_touchStops.size(), kTouchBits);
    for (int b = 0; b < nb; ++b) {
        if (!(mask & touchBit(b))) continue;
        for (const int s : g_touchStops[(size_t)b])
            if (s == moverUid) st = std::min(st, (int)fireB[b] + (0));
    }
    return st;
}

inline bool g_shiftStat = false;

inline bool g_incCheck = false;

inline std::array<int, 8> incNarrowInit() {
    std::array<int, 8> r{};
    static const char* const names[8] = {"e0", "e1", "u0", "u1", "d0", "d1", "k0", "k1"};
    const char* e = std::getenv("DP_INCNARROW");
    if (!e) return r;
    const std::string s = e;
    size_t p = 0;
    while (p < s.size()) {
        size_t q = s.find(',', p);
        if (q == std::string::npos) q = s.size();
        const std::string tok = s.substr(p, q - p);
        const size_t eq = tok.find('=');
        const std::string nm = tok.substr(0, eq);
        const int n = eq == std::string::npos ? 1 : std::atoi(tok.c_str() + eq + 1);
        for (int i = 0; i < 8; ++i) if (nm == names[i]) r[(size_t)i] = n;
        p = q + 1;
    }
    return r;
}
inline const std::array<int, 8> g_incNarrow = incNarrowInit();

constexpr int kReadEdge = 1;
constexpr int kReadPrev = 1;
constexpr int kReadSettle = 1;

constexpr int kSpanEdgeLo = kReadEdge;
constexpr int kSpanEdgeHi = kReadEdge + kReadPrev;
constexpr int kSpanRowsLo = 2 * kReadEdge;
constexpr int kSpanRowsHi = kReadEdge + kReadPrev + kReadSettle;
constexpr int kSpanDateLo = 2 * kReadEdge;

constexpr int kK2Lead = 3 * kReadEdge + kReadPrev, kK2Tail = kReadEdge + kReadPrev + kReadSettle;

inline uint64_t g_dynPlaceGen = 1;
struct IncStats {
    long long seekFull = 0, seekInc = 0, procInc = 0, objsInc = 0;
    long long atLists = 0, atFull = 0, atListObjs = 0;
    long long checked = 0, mismatch = 0;
    long long gpStep = 0;
    long long pTicks = 0, pPlaced = 0, pWakes = 0, pWokeObjs = 0, pSlots = 0;
    long long wListed = 0;
    long long pSwSlots = 0, pSwListed = 0;
    long long builds = 0, buildFail = 0;
    double buildMs = 0;
};
inline IncStats g_incStats;

struct SqStats { std::atomic<long long> objects{0}, heads{0}, visits{0}, passed{0}, checked{0}, anchored{0}, syncs{0}, flips{0}, gated{0}, todoA{0}, listChecked{0}, touchInert{0}, touchRec{0}, trGated{0}, selMade{0}, selReused{0}, selChecked{0}, colIx{0}, colScan{0}, colLooked{0}, colChecked{0}, nsHead{0}, nsGate{0}, nsSync{0}, nsAfter{0}, nsProc{0}, nsCollect{0}, nsHits{0}; };
struct SqTimer { std::atomic<long long>& a; std::chrono::steady_clock::time_point t0; bool on; SqTimer(std::atomic<long long>& x, bool o) : a(x), on(o) { if (on) t0 = std::chrono::steady_clock::now(); } ~SqTimer() { if (on) a.fetch_add((long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(), std::memory_order_relaxed); } };
inline SqStats g_sqStats;
inline std::atomic<bool> g_sqForeign{false};
struct Dynamics;
inline thread_local Dynamics* t_sqDyn = nullptr;

inline const bool g_dynSeekCheck = std::getenv("DYNSEEK_CHECK") != nullptr;
inline std::atomic<long long> g_dynSeekChecks{0}, g_dynSeekDiff{0};

struct CenStats {
    long long ticks = 0, n = 0;
    long long zone[3][2] = {};
    long long never[2] = {}, behindCatch[2] = {};
    long long idleFired = 0, idleUnfired = 0;
};
inline CenStats g_cen;

struct IncState {
    uint64_t gen = ~0ull;
    uint32_t sig = 0;
    bool valid = false;
    bool settled = false;
    bool lastFull = false;
    int evT0 = 0, evT1 = -1;
    std::vector<uint32_t> always;
    std::vector<uint32_t> atList;
    std::vector<uint32_t> nonPure;
    std::vector<uint32_t> evStart;
    std::vector<uint32_t> evObj;
    std::vector<uint32_t> proc;
    int procT = INT_MIN;
    int runLen = 0;
    bool failed = false;
    int atT = INT_MIN;

    std::vector<uint32_t> dList;
    std::vector<int> dTrigs;
    std::vector<std::pair<int, double>> dEv;
    std::vector<int> dFire;
    int dNext = INT_MAX;
    bool dKnown = false;
    std::vector<uint32_t> procD;
    std::vector<uint32_t> procE;

    bool procShort = false;
    std::vector<uint32_t> procTodo, procF;
    size_t procCut = 0, firstCut = 0;

    struct PSlot {
        uint32_t obj = 0;
        int anchor = -1;
        bool rows = false;
        int rowT1 = 0, rowTL = 0;
        int e0 = 0, e1 = -1;
        int u0 = 0, u1 = -1;
        int d0 = 0, d1 = -1;
        int force = INT_MIN;
        uint32_t p0 = 0, p1 = 0;
        uint32_t w0 = 0, w1 = 0;
        uint32_t v0 = 0, v1 = 0;
    };
    std::vector<int> pUA, pUB;

    std::vector<int> pSwTrig;
    std::vector<double> pSwAt;

    std::vector<int> wUntil;
    std::vector<uint32_t> wList, wBuf, wBufF;
    bool wSorted = true;
    std::vector<PSlot> pSlot;
    std::vector<int32_t> pSlotOf;
    std::vector<int> pPartTrig;
    std::vector<int> pPartDur;
    std::vector<std::vector<uint32_t>> pDep;
    std::vector<int> pFire;
    bool pKnown = false;
    std::vector<uint32_t> pWoke;
    IncState() = default;
    IncState(const IncState&) {}
    IncState& operator=(const IncState&) { IncState fresh; *this = std::move(fresh); return *this; }
    IncState(IncState&&) = default;
    IncState& operator=(IncState&&) = default;
};

using SupHits = std::vector<std::pair<int, double>>;
inline void (*g_supplyHitsHook)(double x0, double x1, SupHits& out) = nullptr;
inline std::atomic<long long> g_supHitAdded{0};
struct Dynamics {

    std::vector<Obj> objs;
    std::vector<DynRows> samples;

    std::vector<uint8_t> everRot;

    std::vector<double> obbBc0, obbBs0;

    std::vector<int> obbLatchT;
    void obbLatch(size_t i, int t, double rotDeg) {
        if (i >= obbLatchT.size() || obbLatchT[i] < 0) return;
        double d = std::fmod(std::fabs(rotDeg - objs[i].rot), 360.0);
        if (d > 180.0) d = 360.0 - d;
        objs[i].obbOk = (t >= obbLatchT[i] || d > 0.001) ? 1 : 0;
    }

    std::vector<uint8_t> shiftSaid;
    std::vector<size_t> cur;

    enum Bucket : uint8_t { NEAR, PORT, PAD, ORB, SPEED, SLOPE, COIN };
    std::vector<uint8_t> bucket;

    std::vector<uint8_t> formula;

    std::vector<uint8_t> formulaLock;

    std::vector<float> prevCy;
    bool lastStep1 = false;

    std::vector<float> baseCy, baseSy0, baseSy1;

    std::vector<float> baseHw, baseHh, baseOhw, baseOhh;

    std::vector<double> baseTpY;

    void carryTpY(size_t i, double dy) {

        if (objs[i].type == 28 && i < baseTpY.size() && baseTpY[i] != 0.0)
            objs[i].tpY = baseTpY[i] + dy;
    }
    std::vector<uint8_t> on;

    std::vector<std::vector<OnEvent>> onEv;
    std::vector<uint8_t> onInit;

    std::vector<std::vector<OnEvent>> disarmEv;
    std::vector<uint8_t> disarmInit;

    std::vector<uint8_t> disarmDep;

    std::vector<std::vector<int>> areaOf;
    std::vector<double> areaBaseX, areaBaseY;

    std::vector<double> areaBaseHa, areaBaseHb, areaBaseRot;
    std::vector<uint8_t> areaArmed;

    std::vector<uint8_t> areaAdd;

    bool areaAddDisp(size_t i, double bx, double& dx, double& dy) const {
        dx = dy = 0.0;
        if (i >= areaAdd.size() || !areaAdd[i]) return false;
        for (const int k : areaOf[i]) {
            const AreaAct& a = g_areas[(size_t)k];
            if (areaPxPrev < a.cx) continue;
            double ax = 0.0, ay = 0.0;
            if (areaDisp(a, bx, areaCentreX(a, areaPxPrev, areaTickPrev), ax, ay)) { dx += ax; dy += ay; }
        }
        return true;
    }
    double areaPxPrev = 0.0;
    int areaTickPrev = 0;

    template <class T, class H, class R>
    bool areaPlace(size_t i, T& cx, T& cy, H* hw = nullptr, H* hh = nullptr, R* rotv = nullptr) const {
        if (i >= areaArmed.size() || !areaArmed[i]) return false;
        const AreaPose p = areaPoseOf(areaOf[i], areaBaseX[i], areaBaseY[i], areaBaseHa[i], areaBaseHb[i],
                                      areaBaseRot[i], areaPxPrev, areaTickPrev);
        cx = (T)p.cx;
        cy = (T)p.cy;
        if (p.sized) {
            if (hw) *hw = (H)p.hw;
            if (hh) *hh = (H)p.hh;
            if (rotv) *rotv = (R)p.rot;
        }
        if (g_dynDbg == objs[i].uid)
            std::printf("areamove: uid=%d px(prev)=%.3f -> (%.3f,%.3f) half (%.3f,%.3f) rot %.2f\n", objs[i].uid,
                        areaPxPrev, p.cx, p.cy, p.hw, p.hh, p.rot);
        return true;
    }

    std::vector<std::vector<uint8_t>> offBox;

    std::vector<TouchMask> trigMask;

    std::vector<uint8_t> recAuto;

    std::vector<uint8_t> extOk;
    std::vector<float> extVx, extVy;
    std::vector<int> extCap;
    void prepareExtend() {
        extOk.assign(objs.size(), 0);
        extVx.assign(objs.size(), 0.f);
        extVy.assign(objs.size(), 0.f);
        extCap.assign(objs.size(), 0);
        int maxT = -1;
        for (const auto& sm : samples)
            if (!sm.empty()) maxT = std::max(maxT, sm.back().t);

        maxT = std::max(maxT, groupsEnd);
        for (size_t i = 0; i < samples.size(); ++i) {
            const auto& sm = samples[i];
            if (sm.size() < 3 || sm.back().t != maxT) continue;

            if (i < autoParts.size() && !autoParts[i].empty()) continue;
            const DynSample& a = sm[sm.size() - 3];
            const DynSample& b = sm[sm.size() - 2];
            const DynSample& c = sm.back();
            if (b.t != c.t - 1 || a.t != b.t - 1) continue;
            const float v1x = c.cx - b.cx, v1y = c.cy - b.cy, v2x = b.cx - a.cx, v2y = b.cy - a.cy;
            if (std::fabs(v1x - v2x) > 0.02f || std::fabs(v1y - v2y) > 0.02f) continue;
            if (std::fabs(v1x) < 0.05f && std::fabs(v1y) < 0.05f) continue;

            int run = 2;
            bool reachedFirstRow = true;
            for (size_t k = sm.size() - 3; k > 0; --k) {
                if (sm[k].t != sm[k - 1].t + 1
                    || std::fabs((sm[k].cx - sm[k - 1].cx) - v1x) > 0.02f
                    || std::fabs((sm[k].cy - sm[k - 1].cy) - v1y) > 0.02f) { reachedFirstRow = false; break; }
                ++run;
            }

            const bool startUnknown = reachedFirstRow;
            int cap = -1;
            if (i < partsAny.size()) {
                for (const AutoPart& p : partsAny[i]) {
                    if (p.ease != 0 || p.dur <= 0.0) continue;
                    if (std::fabs(p.dx / p.dur - v1x) > 0.02 || std::fabs(p.dy / p.dur - v1y) > 0.02) continue;
                    cap = std::max(cap, std::max(0, (int)std::lround(p.dur) - run));
                }
            }
            if (startUnknown && cap >= 0) cap = -1;
            if (cap <= 0) continue;
            extOk[i] = 1; extVx[i] = v1x; extVy[i] = v1y; extCap[i] = cap;
        }
    }

    std::vector<uint8_t> recOk;
    std::vector<float> recVx, recVy, recVr, recVhw, recVhh;
    void prepareRecEnd() {
        const size_t n = objs.size();
        recOk.assign(n, 0);
        recVx.assign(n, 0.f); recVy.assign(n, 0.f); recVr.assign(n, 0.f);
        recVhw.assign(n, 0.f); recVhh.assign(n, 0.f);
        int maxT = -1;
        for (const auto& sm : samples)
            if (!sm.empty()) maxT = std::max(maxT, sm.back().t);
        maxT = std::max(maxT, groupsEnd);
        for (size_t i = 0; i < samples.size() && i < n; ++i) {
            const auto& sm = samples[i];
            if (sm.size() < 3 || sm.back().t != maxT) continue;
            const DynSample& a = sm[sm.size() - 3];
            const DynSample& b = sm[sm.size() - 2];
            const DynSample& c = sm.back();
            if (b.t != c.t - 1 || a.t != b.t - 1) continue;
            const float vx = c.cx - b.cx, vy = c.cy - b.cy, vr = c.rot - b.rot;
            if (std::fabs(vx - (b.cx - a.cx)) > 0.02f || std::fabs(vy - (b.cy - a.cy)) > 0.02f
                || std::fabs(vr - (b.rot - a.rot)) > 0.01f)
                continue;
            if (std::fabs(vx) < 0.05f && std::fabs(vy) < 0.05f && std::fabs(vr) < 0.005f) continue;
            recOk[i] = 1; recVx[i] = vx; recVy[i] = vy; recVr[i] = vr;
            recVhw[i] = c.hw - b.hw; recVhh[i] = c.hh - b.hh;
        }
    }

    int recEndTicks(size_t i, int tr) const {
        if (i >= recOk.size() || !recOk[i]) return 0;
        const auto& sm = samples[i];
        if (sm.empty() || tr <= sm.back().t) return 0;
        return std::min(tr - sm.back().t, kRecEndExtendTicks);
    }

    struct RotTail { int a; double cx, cy, total, durT, erate; int ease; uint8_t lock, own; };
    std::vector<std::vector<RotTail>> rotTail;
    std::vector<uint8_t> rotTailMove;
    std::vector<float> rotBoxW, rotBoxH;
    int rotTailMaxT = -1;

    struct RigTail { int t0 = -1; int lockA = 1 << 30, lockB = -1; std::vector<float> x, y, r; };
    std::vector<RigTail> rigTail;

    std::vector<std::vector<OnEvent>> tailOnEv;
    std::vector<uint8_t> tailOnBox;
    int tailRecEnd = -1;
    int groupsEnd = -1;

    bool rotTailFrom(size_t i, int tl, int t, double& cx, double& cy, float& rot) const {
        bool moved = false;
        for (const RotTail& r : rotTail[i]) {
            const int F = g_autoTrig[(size_t)r.a].fireT;
            if (F < 0) continue;
            auto theta = [&](int tau) -> double {
                if (tau <= F) return 0.0;
                const double u = r.durT > 0.0 ? std::min(1.0, (double)(tau - F) / r.durT) : 1.0;
                return r.total * gdEase(r.ease, r.erate, u);
            };
            const double d = theta(t) - theta(tl);
            if (d == 0.0) continue;

            if (!r.own) {
                const double a = -d * (3.14159265358979 / 180.0);
                const double c = std::cos(a), s = std::sin(a);
                const double rx = cx - r.cx, ry = cy - r.cy;
                cx = r.cx + c * rx - s * ry;
                cy = r.cy + s * rx + c * ry;
            }
            if (!r.lock) rot += (float)d;
            moved = true;
        }
        return moved;
    }

    void recEndAxis(size_t i, double rotDeg) {

        if (i < obbLatchT.size() && obbLatchT[i] >= 0 && !objs[i].obbOk) {
            double d = std::fmod(std::fabs(rotDeg - objs[i].rot), 360.0);
            if (d > 180.0) d = 360.0 - d;
            if (d > 0.001) objs[i].obbOk = 1;
        }
        if (!objs[i].obbOk || i >= everRot.size() || !everRot[i] || i >= obbBc0.size()) return;
        const double a = -(rotDeg - objs[i].rot) * (3.14159265358979 / 180.0);
        const double ca = std::cos(a), sa = std::sin(a);
        objs[i].bc = obbBc0[i] * ca - obbBs0[i] * sa;
        objs[i].bs = obbBc0[i] * sa + obbBs0[i] * ca;
    }    std::vector<float> trigDx, trigDy;
    std::vector<double> trigDur;
    std::vector<int> trigEase;
    std::vector<double> trigErate;

    std::vector<int> trigRecFire;
    std::vector<uint8_t> tgMv;

    std::vector<int> boxRecEntry;

    std::vector<int> recLag;

    std::vector<int> autoLag;

    std::vector<uint8_t> autoClosed;

    std::vector<int> autoAnchor;

    std::vector<uint8_t> anchorUnrec;

    std::vector<int> recAnchorX;

    std::vector<uint8_t> recSelfFire;

    std::vector<uint8_t> touchLeads;

    std::vector<int> recOwnMove;

    std::vector<uint8_t> autoReach;
    std::vector<float> autoDx, autoDy;
    std::vector<double> autoDur;
    std::vector<int> autoEase;
    std::vector<double> autoErate;

    struct AutoPart {
        int trig; float dx, dy; double dur; int ease; double erate;

        int mover = 0;
        uint8_t tmode = 0;
        float tdx = 0.f, tdy = 0.f;

        int lag = 0;
    };
    std::vector<std::vector<AutoPart>> autoParts;
    std::vector<std::vector<AutoPart>> partsAny;

    std::vector<uint8_t> rotSplit;

    std::vector<uint8_t> bootRows;
    bool fromBootRows(size_t i) const { return i < bootRows.size() && bootRows[i]; }

    std::vector<std::vector<AutoPart>> touchParts;

    std::vector<double> autoLock;
    std::vector<int> autoLockTrig;

    std::vector<std::vector<std::array<double, 4>>> autoLockExtra;
    void addExtraLocks(size_t i, int t, double px, TouchMask mask, FireTicks fireB, double& cx) const {
        if (i >= autoLockExtra.size()) return;
        for (const std::array<double, 4>& L : autoLockExtra[i]) {
            const int k = (int)L[0];
            if (k < 0 || (size_t)k >= g_autoTrig.size() || autoFireT(k, mask, fireB) < 0) continue;
            AutoTrig& A = g_autoTrig[(size_t)k];
            const int lockT0 = A.fireT - A.delay;
            int lockEnd = lockT0 + (int)L[1];
            lockEnd = std::min(lockEnd, autoStopT(k));
            lockEnd = std::min(lockEnd, touchStopTick(mask, fireB, (int)L[2] != 0 ? (int)L[2] : A.uid));
            const double from = std::isnan(L[3]) ? A.fireX : L[3];
            if (t >= lockT0 && t <= lockEnd) {
                A.lockWrite(px);
                cx += (px - from) * lockMod(A);
            } else if (t > lockEnd) {
                cx += (A.lockRead() - from) * lockMod(A);
            }
        }
    }

    std::vector<int> lockMover;
    void prepareLockMover() {
        lockMover.assign(objs.size(), 0);
        for (size_t i = 0; i < objs.size() && i < autoLockTrig.size(); ++i) {
            const int k = autoLockTrig[i];
            if (k < 0 || (size_t)k >= g_autoTrig.size()) continue;
            const AutoTrig& A = g_autoTrig[(size_t)k];
            int mv = A.uid;
            for (const TrigCtl& c : A.ctl)
                if (c.uid == objs[i].uid && c.lockTicks > 0.0 && c.mover != 0) { mv = c.mover; break; }
            lockMover[i] = mv;
        }
    }

    std::vector<double> touchLock;

    bool autoLockXOnly(size_t i) const {
        if (i >= autoParts.size()) return true;
        for (const AutoPart& p : autoParts[i])
            if (std::fabs(p.dx) > 0.001f) return false;
        return true;
    }
    bool anyTrig = false;
    bool anyAuto = false;
    int lastT = -1;

    uint64_t lastGroupKey = 0;
    bool lastGroupKeyValid = false;
    std::vector<double> gpCx, gpCy;
    template <class F> void forEachNonPure(F&& f) {
        const bool q = sq.active;
        if (inc.valid && inc.gen == g_dynPlaceGen && byBucketN == objs.size()) { for (uint32_t i : ((q && sq.walkOn) ? sq.walk : inc.nonPure)) { if (q && sq.skip[i]) continue; f((size_t)i); } }
        else { for (size_t i = 0; i < objs.size(); ++i) if (!(q && sq.skip[i]) && !isPure(i)) f(i); }
    }

    struct Quiet {
        Quiet() = default;
        Quiet(const Quiet&) {}
        Quiet& operator=(const Quiet&) { Quiet fresh; *this = std::move(fresh); return *this; }
        Quiet(Quiet&&) = default;
        Quiet& operator=(Quiet&&) = default;
        bool built = false, on = false, check = false, cmp = true, active = false, walkOn = false;
        size_t nObjs = 0; uint64_t gen = 0;
        std::vector<uint32_t> s;
        std::vector<int32_t> slot;
        std::vector<uint8_t> skip;
        std::vector<uint8_t> stable;
        std::vector<uint32_t> todo;
        std::vector<uint32_t> hard, walk;
        uint64_t hardFor = ~0ull;
        std::vector<Obj> snap; std::vector<uint8_t> snapOn; std::vector<float> snapPcy;
        int lastT = INT_MIN; bool lastStep1 = false; uint64_t epoch = 0; long long applies = 0;
        uint64_t epochHead = 0;

        std::vector<uint8_t> anch;
        std::vector<uint8_t> res;
        std::vector<uint32_t> resList;

        std::vector<uint8_t> gres; std::vector<uint32_t> gresList; bool gpOpen = false;
        std::vector<uint32_t> aK;
        std::vector<uint32_t> tiK;
        int tiRowT = INT_MIN;
        std::vector<std::pair<uint32_t, uint32_t>> tiSw;

        struct TrBox { int box = -1; std::vector<uint32_t> k; int r1 = INT_MAX, t0 = INT_MIN; long long q = LLONG_MAX; std::vector<int> sw; };
        std::vector<TrBox> trBox;
        std::vector<uint32_t> mK;
        std::vector<int> aUid;

        std::vector<uint8_t> qc; std::vector<uint32_t> qK; int qT = INT_MIN; std::vector<int> qFire;
        std::vector<uint32_t> todoA;
        std::vector<uint8_t> woke;
        SupOnMirror mir;
        std::vector<uint32_t> flipJ;
        std::vector<uint32_t> sel;
        bool selOk = false; int selT = INT_MIN;

        uint64_t selMut = ~0ull, selBuilds = ~0ull; int selLo = INT_MIN; long long selHi = LLONG_MIN;
        long long syncs = 0, flips = 0, gated = 0;

        std::vector<uint32_t> alwHard; std::vector<uint8_t> inAlw; uint64_t alwFor = ~0ull;
        std::vector<uint32_t> tNow;

        struct Ix {
            bool live = false;
            size_t hardN = (size_t)-1;
            std::vector<std::vector<uint32_t>> hard;
            std::vector<std::vector<std::vector<uint32_t>>> cell;
            std::vector<std::vector<uint32_t>> wide;
            std::vector<int32_t> at, pos;
        } ix;
    } sq;

    static constexpr double kIxW = 128.0, kIxHw = 256.0;
    static constexpr int kIxCells = 4096;
    static int sqIxCellOf(double x) { const double c = std::floor(x / kIxW); return c < 0.0 ? 0 : c > (double)(kIxCells - 1) ? kIxCells - 1 : (int)c; }
    void sqIxClear() {
        for (auto& b : sq.ix.cell) for (auto& c : b) c.clear();
        for (auto& w : sq.ix.wide) w.clear();
        std::fill(sq.ix.at.begin(), sq.ix.at.end(), -2);
    }
    void sqIxAdd(size_t k) {
        Quiet::Ix& X = sq.ix;
        if (X.at.size() != sq.s.size()) { X.at.assign(sq.s.size(), -2); X.pos.assign(sq.s.size(), 0); }
        if (X.at[k] != -2) return;
        const uint32_t i = sq.s[k];
        const size_t b = bucket[i];
        if (X.cell.size() <= b) { X.cell.resize(b + 1); X.wide.resize(b + 1); }
        const Obj& o = objs[i];
        const bool celled = std::isfinite(o.cx) && o.hw >= 0 && o.hw <= kIxHw;
        if (celled && X.cell[b].empty()) X.cell[b].resize((size_t)kIxCells);
        std::vector<uint32_t>& l = celled ? X.cell[b][(size_t)sqIxCellOf(o.cx)] : X.wide[b];
        X.at[k] = celled ? sqIxCellOf(o.cx) : -1; X.pos[k] = (int32_t)l.size();
        l.push_back(i);
    }
    void sqIxDel(size_t k) {
        Quiet::Ix& X = sq.ix;
        if (k >= X.at.size() || X.at[k] == -2) return;
        const size_t b = bucket[sq.s[k]];
        std::vector<uint32_t>& l = X.at[k] >= 0 ? X.cell[b][(size_t)X.at[k]] : X.wide[b];
        const size_t p = (size_t)X.pos[k];
        if (p + 1 != l.size()) { l[p] = l.back(); X.pos[(size_t)sq.slot[l[p]]] = (int32_t)p; }
        l.pop_back();
        X.at[k] = -2;
    }
    bool sqIxUsable(uint8_t b) const {
        return sq.built && sq.on && !sq.check && sq.ix.live && sq.ix.hardN == objs.size() && b < sq.ix.hard.size() && seekEpoch == sq.epoch && applyImplCalls == sq.applies && lastT == sq.lastT
            && !g_sqForeign.load(std::memory_order_relaxed);
    }
    long long applyImplCalls = 0;
    uint64_t pSlotMut = 0;
    uint64_t incBuilds = 0;

    bool sqTouchInert(size_t i) const {
        if (!g_supplyOnSyncHook || !trigMask[i]) return false;
        if ((i < onEv.size() && !onEv[i].empty()) || (i < formula.size() && formula[i]) || (i < autoLockTrig.size() && autoLockTrig[i] >= 0) || (i < rigTail.size() && rigTail[i].lockB >= 0)
            || (i < areaArmed.size() && areaArmed[i]) || (i < areaAdd.size() && areaAdd[i]) || (i < disarmDep.size() && disarmDep[i])
            || (i < armDep.size() && armDep[i]))
            return false;
        if (i >= samples.size() || samples[i].size() != 1 || objs[i].uid < 0) return false;
        if (i >= trigRecFire.size() || trigRecFire[i] >= 0) return false;
        if (i >= trigDx.size() || i >= trigDy.size() || trigDx[i] != 0.f || trigDy[i] != 0.f) return false;
        if (i >= touchParts.size() || !touchParts[i].empty() || i >= autoParts.size() || !autoParts[i].empty()) return false;
        if (i >= autoAnchor.size() || autoAnchor[i] >= 0) return false;
        if (i < recAuto.size() && recAuto[i]) return false;
        if (i < touchLock.size() && touchLock[i] > 0.0) return false;
        if (i < formulaLock.size() && formulaLock[i]) return false;
        if (i < disarmEv.size() && !disarmEv[i].empty()) return false;
        if (i < obbLatchT.size() && obbLatchT[i] >= 0) return false;
        if (i < rotTail.size() && !rotTail[i].empty()) return false;
        if (i < offBox.size() && !offBox[i].empty()) return false;
        if (i < rotSplit.size() && rotSplit[i]) return false;
        if (i < rigTail.size() && !rigTail[i].x.empty()) return false;
        if (i < extOk.size() && extOk[i]) return false;
        if (i < recOk.size() && recOk[i]) return false;
        if (objs[i].pendBox >= 0) return false;
        return true;
    }

    bool sqTouchRec(size_t i) const {
        if (!trigMask[i]) return false;
        int nb = 0; for (int b = 0; b < kTouchBits; ++b) if (trigMask[i].test(b)) ++nb;
        if (nb != 1) return false;
        if ((i < onEv.size() && !onEv[i].empty()) || (i < formula.size() && formula[i]) || (i < autoLockTrig.size() && autoLockTrig[i] >= 0) || (i < rigTail.size() && rigTail[i].lockB >= 0)
            || (i < areaArmed.size() && areaArmed[i]) || (i < areaAdd.size() && areaAdd[i]) || (i < disarmDep.size() && disarmDep[i]) || (i < armDep.size() && armDep[i]))
            return false;
        if (i >= samples.size() || samples[i].size() < 2) return false;
        if (g_supplyOnHook && togRec(i)) return false;
        const auto& sm = samples[i];
        for (const DynSample& r : sm) if (r.cx != sm[0].cx || r.cy != sm[0].cy || r.hw != sm[0].hw || r.hh != sm[0].hh || !(r.rot == sm[0].rot)) return false;
        if (i >= trigRecFire.size() || trigRecFire[i] < 0) return false;
        if (i >= trigDx.size() || i >= trigDy.size() || trigDx[i] != 0.f || trigDy[i] != 0.f) return false;
        if (i >= touchParts.size() || !touchParts[i].empty() || i >= autoParts.size() || !autoParts[i].empty()) return false;
        if (i < partsAny.size() && !partsAny[i].empty()) return false;
        if (i >= autoAnchor.size() || autoAnchor[i] >= 0) return false;
        if (i < recAuto.size() && recAuto[i]) return false;
        if (i < touchLock.size() && touchLock[i] > 0.0) return false;
        if (i < formulaLock.size() && formulaLock[i]) return false;
        if (i < disarmEv.size() && !disarmEv[i].empty()) return false;
        if (i < obbLatchT.size() && obbLatchT[i] >= 0) return false;
        if (i < rotTail.size() && !rotTail[i].empty()) return false;
        if (i < offBox.size() && !offBox[i].empty()) return false;
        if (i < rotSplit.size() && rotSplit[i]) return false;
        if (i < rigTail.size() && !rigTail[i].x.empty()) return false;
        if (i < extOk.size() && extOk[i]) return false;
        if (i < recOk.size() && recOk[i]) return false;
        if (objs[i].pendBox >= 0) return false;
        if (i < tailOnEv.size()) for (const OnEvent& e : tailOnEv[i]) if (e.box >= kTouchBits) return false;
        return true;
    }
    bool sqEligible(size_t i) const {
        if (isPure(i)) return false;
        if (!isPureButSupply(i)) return sqTouchInert(i) || sqTouchRec(i);
        if (i < samples.size() && samples[i].size() > 1 && togRec(i) && ((i < autoAnchor.size() && autoAnchor[i] >= 0) || (i < autoParts.size() && !autoParts[i].empty()))) return k1SlotClass(i) || sqQClass(i);
        if (i >= samples.size() || samples[i].size() > 1) return false;
        if ((i < autoAnchor.size() && autoAnchor[i] >= 0) || (i < autoParts.size() && !autoParts[i].empty())) return k1SlotClass(i);
        if (i < obbLatchT.size() && obbLatchT[i] >= 0) return false;
        if (i < rotTail.size() && !rotTail[i].empty()) return false;
        if (i < offBox.size() && !offBox[i].empty()) return false;
        if (i < tailOnEv.size() && !tailOnEv[i].empty()) return false;
        if (i < rotSplit.size() && rotSplit[i]) return false;
        if (i < rigTail.size() && !rigTail[i].x.empty()) return false;
        if (i < extOk.size() && extOk[i]) return false;
        if (i < recOk.size() && recOk[i]) return false;
        if (objs[i].pendBox >= 0) return false;
        return true;
    }
    bool sqSame(size_t k, size_t i) const {
        const float p = i < prevCy.size() ? prevCy[i] : 0.f;
        return std::memcmp(&sq.snap[k], &objs[i], sizeof(Obj)) == 0 && sq.snapOn[k] == on[i] && std::memcmp(&sq.snapPcy[k], &p, sizeof(float)) == 0;
    }

    void sqGateAnchored(int t, TouchMask mask = TouchMask{}, const uint16_t* fireBRaw = nullptr) {
        SqTimer tmG(g_sqStats.nsGate, g_phaseProf);
        sq.todoA.clear();
        sq.selOk = false;

        if (!sq.trBox.empty()) {
            const FireTicks fireB(fireBRaw, fireSink);
            for (const Quiet::TrBox& B : sq.trBox) {
                bool ok = (long long)t >= (long long)B.t0 + kK2Lead - g_incNarrow[6] && (long long)t + kK2Tail - g_incNarrow[7] < (long long)B.r1;
                if (ok && mask.test(B.box)) ok = fireB && (long long)t - (long long)fireB[(size_t)B.box] + 3 < B.q;
                for (size_t q = 0; ok && q < B.sw.size(); ++q) {
                    const int b = B.sw[q];
                    int st = (mask.test(b) && fireB) ? (int)fireB[(size_t)b] : -1;
                    if (g_touchRecEntry[(size_t)b] > 0) st = g_touchRecEntry[(size_t)b];
                    if (st != g_recOwnEntry[(size_t)b]) ok = false;
                }
                if (!ok) for (const uint32_t k : B.k) if (sq.stable[k]) { g_sqStats.trGated.fetch_add(1, std::memory_order_relaxed); sq.stable[k] = 0; if (!sq.check) { sq.skip[sq.s[k]] = 0; sq.todo.push_back(k); sqIxDel(k); } }
            }
        }
        const size_t na = sq.aK.size();
        if (sq.mK.empty()) return;
        const bool incOk = inc.valid && inc.gen == g_dynPlaceGen && byBucketN == objs.size() && !inc.pSlot.empty();
        bool allWoke = !incOk;
        bool anyWoke = false;
        if (incOk) {
            if (!inc.pKnown || inc.pFire.size() != g_autoTrig.size() || inc.pDep.size() != g_autoTrig.size()) allWoke = true;
            else {
                for (size_t b = 0; b < g_autoTrig.size() && !anyWoke; ++b) if (g_autoTrig[b].fireT != inc.pFire[b] && !inc.pDep[b].empty()) anyWoke = true;
                if (anyWoke) {
                    sq.woke.assign(inc.pSlot.size(), 0);
                    for (size_t b = 0; b < g_autoTrig.size(); ++b)
                        if (g_autoTrig[b].fireT != inc.pFire[b]) for (const uint32_t q : inc.pDep[b]) sq.woke[q] = 1;
                }
            }
        }
        auto unst = [&](size_t k) {
            if (!sq.stable[k]) return;
            ++sq.gated; g_sqStats.gated.fetch_add(1, std::memory_order_relaxed);
            sq.stable[k] = 0;
            if (!sq.check) { sq.skip[sq.s[k]] = 0; sq.todo.push_back((uint32_t)k); sqIxDel(k); }
        };

        if (!sq.qK.empty()) {
            bool chg = sq.qT != t || sq.qFire.size() != g_autoTrig.size();
            for (size_t b = 0; !chg && b < g_autoTrig.size(); ++b) chg = g_autoTrig[b].fireT != sq.qFire[b];
            if (chg) {
                for (const uint32_t k : sq.qK) unst((size_t)k);
                sq.qT = t; sq.qFire.resize(g_autoTrig.size());
                for (size_t b = 0; b < g_autoTrig.size(); ++b) sq.qFire[b] = g_autoTrig[b].fireT;
            }
        }

        if (incOk) {
            const bool kept = !allWoke && !anyWoke && sq.selMut == pSlotMut && sq.selBuilds == incBuilds && t >= sq.selLo && (long long)t <= sq.selHi;
            if (kept) {
                for (const uint32_t o : sq.sel) { const int32_t k = sq.slot[o]; if (k >= 0 && sq.anch[(size_t)k]) unst((size_t)k); }
                g_sqStats.selReused.fetch_add(1, std::memory_order_relaxed);
            } else {
                sq.sel.clear();
                long long edge = LLONG_MAX;
                auto span = [&](int a, int b) { if (a > b) return; if (t < a) edge = std::min(edge, (long long)a); else if (t <= b) edge = std::min(edge, (long long)b + 1); };
                for (size_t q = 0; q < inc.pSlot.size(); ++q) {
                    const IncState::PSlot& s = inc.pSlot[q];
                    if (allWoke || (anyWoke && sq.woke[q]) || incPActive(s, t)) {
                        sq.sel.push_back(s.obj);
                        if (s.w1 > s.w0 && g_phaseProf && incPSwActive(s, t)) ++g_incStats.pSwListed;
                        const int32_t k = sq.slot[s.obj];
                        if (k >= 0 && sq.anch[(size_t)k]) unst((size_t)k);
                    }
                    if (s.force >= t) edge = std::min(edge, (long long)s.force + 1);
                    span(s.e0, s.e1); span(s.d0, s.d1);
                    if (incPUseEv(s)) { const int uq = incPUFind(s, t); if (uq >= 0) span(inc.pUA[(size_t)uq], inc.pUB[(size_t)uq]); }
                    else span(s.u0, s.u1);
                    for (uint32_t w = s.w0; w < s.w1; ++w) { const int c = incPSwTick(w); if (c != INT_MIN && c > INT_MIN + 8 && c < INT_MAX - 8) span(c - kPSwLo, c + kPSwHi); }
                }
                if (!allWoke && !anyWoke) { sq.selMut = pSlotMut; sq.selBuilds = incBuilds; sq.selLo = t; sq.selHi = edge - 1; }
                else sq.selMut = ~0ull;
                g_sqStats.selMade.fetch_add(1, std::memory_order_relaxed);
            }
            sq.selOk = true; sq.selT = t;
        } else {
            for (const uint32_t k : sq.aK) unst(k);
        }

        if (!sq.tiK.empty() && (long long)t <= (long long)sq.tiRowT + 2) for (const uint32_t k : sq.tiK) unst(k);

        sq.flipJ.clear();
        { SqTimer tmS(g_sqStats.nsSync, g_phaseProf); g_supplyOnSyncHook(sq.mir, sq.aUid, sq.flipJ); }
        ++sq.syncs; sq.flips += (long long)sq.flipJ.size();
        g_sqStats.syncs.fetch_add(1, std::memory_order_relaxed); g_sqStats.flips.fetch_add((long long)sq.flipJ.size(), std::memory_order_relaxed);
        for (const uint32_t j : sq.flipJ) unst(sq.mK[j]);

        for (const auto& e : sq.tiSw) if (e.second >= sq.mir.v.size() || sq.mir.v[e.second] > 1) unst(e.first);

        if (sq.check) { for (const uint32_t k : sq.aK) if (!sq.stable[k]) sq.todoA.push_back(sq.s[k]); }
        else {
            for (const uint32_t k : sq.todo) if (sq.anch[k]) sq.todoA.push_back(sq.s[k]);
            std::sort(sq.todoA.begin(), sq.todoA.end());
        }
        g_sqStats.todoA.fetch_add((long long)sq.todoA.size(), std::memory_order_relaxed);
        g_sqStats.anchored.store((long long)na, std::memory_order_relaxed);
    }    void sqHead(int t, bool gpWill = false, TouchMask mask = TouchMask{}, const uint16_t* fireB = nullptr) {
        SqTimer tmH(g_sqStats.nsHead, g_phaseProf);
        static const bool chk = std::getenv("K1CHECK") != nullptr;
        if (extOk.size() != objs.size()) prepareExtend();
        if (recOk.size() != objs.size()) prepareRecEnd();
        if (!sq.built || sq.nObjs != objs.size() || sq.gen != g_dynPlaceGen) {
            sq = Quiet();
            sq.built = true; sq.check = chk || g_incCheck; sq.cmp = !g_incCheck; sq.nObjs = objs.size(); sq.gen = g_dynPlaceGen;
            sq.slot.assign(objs.size(), -1); sq.skip.assign(objs.size(), 0);
            if (g_supplyOnHook)
                for (size_t i = 0; i < objs.size(); ++i)
                    if (sqEligible(i)) { sq.slot[i] = (int32_t)sq.s.size(); sq.s.push_back((uint32_t)i); }
            const size_t m = sq.s.size();
            sq.anch.assign(m, 0); sq.res.assign(m, 0); sq.gres.assign(m, 0); sq.qc.assign(m, 0);
            for (size_t k = 0; k < m; ++k) {
                const size_t i = sq.s[k];
                if (k1SlotClass(i)) { sq.anch[k] = 1; sq.aK.push_back((uint32_t)k); sq.mK.push_back((uint32_t)k); sq.aUid.push_back(objs[i].uid); }
                else if (sqQClass(i)) { sq.qc[k] = 1; sq.qK.push_back((uint32_t)k); sq.mK.push_back((uint32_t)k); sq.aUid.push_back(objs[i].uid); }
                else if (trigMask[i] && samples[i].size() > 1) {
                    int b = 0; while (b < kTouchBits && !trigMask[i].test(b)) ++b;
                    Quiet::TrBox* B = nullptr; for (Quiet::TrBox& x : sq.trBox) if (x.box == b) { B = &x; break; }
                    if (!B) { sq.trBox.emplace_back(); B = &sq.trBox.back(); B->box = b; }
                    B->k.push_back((uint32_t)k);
                    const int r1 = samples[i][1].t;

                    const long long c = ((size_t)b < boxRecEntry.size() && boxRecEntry[(size_t)b] >= 0) ? (long long)boxRecEntry[(size_t)b]
                                        : (long long)trigRecFire[i] - kTouchRetimeLat - ((i < recLag.size()) ? std::max(0, recLag[i] - 1) : 0);
                    B->r1 = std::min(B->r1, r1); B->t0 = std::max(B->t0, samples[i][0].t); B->q = std::min(B->q, (long long)r1 - c);
                    if (i < tailOnEv.size()) for (const OnEvent& e : tailOnEv[i]) if (e.box >= 0 && std::find(B->sw.begin(), B->sw.end(), e.box) == B->sw.end()) B->sw.push_back(e.box);
                }
                else if (trigMask[i]) { sq.tiK.push_back((uint32_t)k); sq.mK.push_back((uint32_t)k); sq.aUid.push_back(objs[i].uid); sq.tiRowT = std::max(sq.tiRowT, samples[i][0].t);
                                        if ((i < tailOnEv.size() && !tailOnEv[i].empty()) || (i < tailOnBox.size() && tailOnBox[i])) sq.tiSw.push_back({(uint32_t)k, (uint32_t)(sq.mK.size() - 1)}); }
                else { sq.mK.push_back((uint32_t)k); sq.aUid.push_back(objs[i].uid); }
            }
            g_sqStats.touchInert.store((long long)sq.tiK.size(), std::memory_order_relaxed);
            { long long n = 0; for (const Quiet::TrBox& x : sq.trBox) n += (long long)x.k.size(); g_sqStats.touchRec.store(n, std::memory_order_relaxed); }
            sq.stable.assign(m, 0); sq.snap.resize(m); sq.snapOn.assign(m, 0); sq.snapPcy.assign(m, 0.f);
            sq.todo.resize(m); for (size_t k = 0; k < m; ++k) sq.todo[k] = (uint32_t)k;
            sq.on = m > 0;
            g_sqStats.objects.store((long long)m, std::memory_order_relaxed);
        }
        sq.active = false;
        sq.ix.live = false;
        const bool quiet = g_dynDbg == -1 && g_shiftDbgUid < 0 && !g_shiftStat && !g_geoDumpF;
        if (!sq.on || !quiet || g_sqForeign.load(std::memory_order_relaxed)) { sq.lastT = INT_MIN; sq.mir.v.clear(); sq.todoA.clear(); return; }
        const size_t m = sq.s.size();
        const bool chain = sq.lastT != INT_MIN && (t == sq.lastT || t == sq.lastT + 1) && lastT == sq.lastT && sq.lastStep1 && seekEpoch == sq.epoch && applyImplCalls == sq.applies;
        if (!chain && (sq.check || sq.todo.size() != m)) {
            std::fill(sq.stable.begin(), sq.stable.end(), (uint8_t)0);
            for (size_t k = 0; k < m; ++k) sq.skip[sq.s[k]] = 0;
            sq.todo.resize(m); for (size_t k = 0; k < m; ++k) sq.todo[k] = (uint32_t)k;
            sqIxClear();
        }

        if (gpWill && !sq.resList.empty()) {
            for (const uint32_t k : sq.resList) if (sq.stable[k] && sq.res[k]) { sq.stable[k] = 0; if (!sq.check) { sq.skip[sq.s[k]] = 0; sq.todo.push_back(k); sqIxDel(k); } }
            sq.resList.clear();
        }

        if (!gpWill && !sq.gresList.empty()) {
            for (const uint32_t k : sq.gresList) {
                if (sq.stable[k] && sq.gres[k]) { sq.stable[k] = 0; if (!sq.check) { sq.skip[sq.s[k]] = 0; sq.todo.push_back(k); sqIxDel(k); } }
                sq.gres[k] = 0;
            }
            sq.gresList.clear();
        }
        sq.gpOpen = gpWill;
        sqGateAnchored(t, mask, fireB);
        sq.epochHead = seekEpoch;
        auto snapOne = [&](size_t k) { const size_t i = sq.s[k]; std::memcpy(&sq.snap[k], &objs[i], sizeof(Obj)); sq.snapOn[k] = on[i]; sq.snapPcy[k] = i < prevCy.size() ? prevCy[i] : 0.f; };
        if (sq.check) { for (size_t k = 0; k < m; ++k) snapOne(k); }
        else { const bool willSeek = t != lastT; for (const uint32_t k : sq.todo) { if (willSeek && k < sq.qc.size() && sq.qc[k]) continue; snapOne(k); } }

        sq.walkOn = false;
        if (!sq.check && sq.todo.size() != m && inc.valid && inc.gen == g_dynPlaceGen && byBucketN == objs.size()) {
            if (sq.hardFor != incBuilds) {
                sq.hard.clear();
                for (const uint32_t i : inc.nonPure) if (sq.slot[i] < 0) sq.hard.push_back(i);
                sq.hardFor = incBuilds;
            }
            std::sort(sq.todo.begin(), sq.todo.end());
            sq.walk.clear();
            size_t a = 0;
            for (const uint32_t k : sq.todo) { const uint32_t i = sq.s[k]; while (a < sq.hard.size() && sq.hard[a] < i) sq.walk.push_back(sq.hard[a++]); sq.walk.push_back(i); }
            while (a < sq.hard.size()) sq.walk.push_back(sq.hard[a++]);
            sq.walkOn = true;
        }
        g_sqStats.heads.fetch_add(1, std::memory_order_relaxed);
        g_sqStats.visits.fetch_add((long long)m, std::memory_order_relaxed);
        if (!sq.check) g_sqStats.passed.fetch_add((long long)(m - sq.todo.size()), std::memory_order_relaxed);
        sq.active = true;
        t_sqDyn = this;
    }
    void sqAfterA() {
        if (!sq.active) return;
        SqTimer tmA(g_sqStats.nsAfter, g_phaseProf);
        sq.active = false;
        const size_t m = sq.s.size();
        const bool sought = seekEpoch != sq.epochHead;
        long long checked = 0;
        size_t keep = 0;
        const size_t nDo = sq.check ? m : sq.todo.size();
        for (size_t q = 0; q < nDo; ++q) {
            const size_t k = sq.check ? q : (size_t)sq.todo[q];
            const size_t i = sq.s[k];
            const bool qk0 = k < sq.qc.size() && sq.qc[k];
            const bool same = (qk0 && sought && !sq.check) ? true : sqSame(k, i);
            if (sq.check && sq.cmp && sq.stable[k]) {
                ++checked;
                if (!same) {
                    const unsigned char* pa = (const unsigned char*)&sq.snap[k]; const unsigned char* pb = (const unsigned char*)&objs[i];
                    size_t off = 0; while (off < sizeof(Obj) && pa[off] == pb[off]) ++off;
                    std::printf("sqcheck: MISMATCH t=%d uid=%d: the rule would pass the object by and the walks changed it (first differing byte %zu of %zu; cx %.4f->%.4f cy %.4f->%.4f "
                                "dcx %.6f->%.6f dcy %.6f->%.6f pcy %.4f->%.4f on %d->%d)\n", lastT, objs[i].uid, off, sizeof(Obj), sq.snap[k].cx, objs[i].cx, sq.snap[k].cy, objs[i].cy,
                                sq.snap[k].dcx, objs[i].dcx, sq.snap[k].dcy, objs[i].dcy, sq.snap[k].pcy, objs[i].pcy, (int)sq.snapOn[k], (int)on[i]);
                    {
                        const int32_t q = i < inc.pSlotOf.size() ? inc.pSlotOf[i] : -1;
                        std::printf("sqcheck: object %zu anchored=%d slot=%d slotActive=%d sel=%d woke=%d sought=%d lastStep1=%d lastT=%d t0=%d rows=%zu autoAnchor=%d fireT=%d prevCy=%.6f\n", i, (int)sq.anch[k], (int)q,
                                    q >= 0 ? (int)incPActive(inc.pSlot[(size_t)q], lastT) : -1, (int)std::binary_search(sq.sel.begin(), sq.sel.end(), (uint32_t)i), q >= 0 && (size_t)q < sq.woke.size() ? (int)sq.woke[(size_t)q] : -1,
                                    (int)(seekEpoch != sq.epochHead), (int)lastStep1, lastT, samples[i].empty() ? -1 : samples[i][0].t, samples[i].size(), i < autoAnchor.size() ? autoAnchor[i] : -2,
                                    (i < autoAnchor.size() && autoAnchor[i] >= 0 && (size_t)autoAnchor[i] < g_autoTrig.size()) ? g_autoTrig[(size_t)autoAnchor[i]].fireT : -2, i < prevCy.size() ? (double)prevCy[i] : 0.0);
                    }
                    std::fflush(stdout);
                    std::abort();
                }
            }

            const bool qk = k < sq.qc.size() && sq.qc[k]; const bool st = sought ? (lastStep1 && (same || qk)) : ((sq.stable[k] || qk) && same);
            sq.stable[k] = st ? 1 : 0;

            if (st) { const bool rs = objs[i].dcx != 0.0 || objs[i].dcy != 0.0 || !(objs[i].pcy == (float)objs[i].cy) || ((sq.anch[k] || qk0) && i < prevCy.size() && !(prevCy[i] == (float)objs[i].cy));
                      if (rs && !sq.res[k]) sq.resList.push_back((uint32_t)k); sq.res[k] = rs ? 1 : 0; } else sq.res[k] = 0;

            if (st && (sq.anch[k] || qk0)) {
                const float fy = (float)objs[i].cy;
                const bool nfix = i < prevCy.size() && prevCy[i] == fy && objs[i].pcy == fy && objs[i].dcx == objs[i].cx - (double)(float)objs[i].cx && objs[i].dcy == objs[i].cy - (double)fy;
                if (!nfix && !sq.gres[k]) sq.gresList.push_back((uint32_t)k);
                sq.gres[k] = nfix ? 0 : 1;
            } else sq.gres[k] = 0;
            if (!sq.check) { sq.skip[i] = st ? 1 : 0; if (!st) sq.todo[keep++] = (uint32_t)k; else sqIxAdd(k); }
        }
        if (!sq.check) sq.todo.resize(keep);
        if (!sq.check && byBucketN == objs.size()) {
            if (sq.ix.hardN != objs.size()) {
                sq.ix.hard.assign(byBucket.size(), {});
                for (size_t b = 0; b < byBucket.size(); ++b) for (const uint32_t i : byBucket[b]) if (sq.slot[i] < 0) sq.ix.hard[b].push_back(i);
                sq.ix.hardN = objs.size();
            }
            sq.ix.live = true;
        }
        if (checked) g_sqStats.checked.fetch_add(checked, std::memory_order_relaxed);
        sq.lastT = lastT; sq.lastStep1 = lastStep1; sq.epoch = seekEpoch; sq.applies = applyImplCalls;
    }

    bool sqTouch(const Obj* o) {
        if (objs.empty() || o < objs.data() || o >= objs.data() + objs.size()) return false;
        const size_t i = (size_t)(o - objs.data());
        incSupplyWrote(i);
        if (sq.built && i < sq.slot.size() && sq.slot[i] >= 0) {
            const size_t k = (size_t)sq.slot[i];
            if (sq.stable[k]) { sq.stable[k] = 0; if (!sq.check) { sq.skip[i] = 0; sq.todo.push_back((uint32_t)k); sqIxDel(k); } }
        }
        return true;
    }

    void incSupplyWrote(size_t i) {
        if (!inc.valid) return;
        if (inc.wUntil.size() != objs.size()) { inc.wUntil.assign(objs.size(), INT_MIN); inc.wList.clear(); }
        if (inc.wUntil[i] == INT_MIN) { inc.wList.push_back((uint32_t)i); inc.wSorted = false; }
        inc.wUntil[i] = lastT + kWroteTicks;
    }
    static constexpr int kWroteTicks = 2;

    const std::vector<uint32_t>& incWrote(int t) {
        std::vector<uint32_t>& w = inc.wList;
        size_t keep = 0;
        for (size_t k = 0; k < w.size(); ++k) {
            const int u = inc.wUntil[w[k]];
            if (u < t || (long long)u > (long long)t + kWroteTicks) { inc.wUntil[w[k]] = INT_MIN; continue; }
            w[keep++] = w[k];
        }
        w.resize(keep);
        if (!inc.wSorted) { std::sort(w.begin(), w.end()); inc.wSorted = true; }
        return w;
    }
    const std::vector<uint32_t>* incWithWrote(const std::vector<uint32_t>* l, int t, std::vector<uint32_t>& buf) {
        if (inc.wList.empty()) return l;
        const std::vector<uint32_t>& w = incWrote(t);
        if (w.empty()) return l;
        buf.clear();
        std::set_union(l->begin(), l->end(), w.begin(), w.end(), std::back_inserter(buf));
        g_incStats.wListed += (long long)(buf.size() - l->size());
        return &buf;
    }

    bool sqShortOk() {
        if (!sq.active || sq.check || sq.todo.size() * 8 > sq.s.size() || !inc.valid) return false;
        if (sq.alwFor != incBuilds) {
            sq.inAlw.assign(sq.s.size(), 0); sq.alwHard.clear();
            for (const uint32_t i : inc.always) { const int32_t k = sq.slot[i]; if (k >= 0) sq.inAlw[(size_t)k] = 1; else sq.alwHard.push_back(i); }
            sq.alwFor = incBuilds;
        }
        return true;
    }
    void sqTodoAlways(std::vector<uint32_t>& out) const {
        out.clear();
        for (const uint32_t k : sq.todo) if (sq.inAlw[k]) out.push_back(sq.s[k]);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }

    void sqListCheck(const std::vector<uint32_t>& l, const char* what, int t) {
        std::vector<uint32_t> full;
        std::set_union(l.begin(), l.end(), inc.always.begin(), inc.always.end(), std::back_inserter(full));
        size_t a = 0; bool same = true;
        for (const uint32_t i : full) {
            if (sq.active && sq.skip[i]) continue;
            while (a < l.size() && (sq.active && sq.skip[l[a]])) ++a;
            if (a >= l.size() || l[a] != i) { same = false; break; }
            ++a;
        }
        while (same && a < l.size()) { if (!(sq.active && sq.skip[l[a]])) same = false; ++a; }
        for (size_t q = 1; same && q < l.size(); ++q) same = l[q - 1] < l[q];
        g_sqStats.listChecked.fetch_add(1, std::memory_order_relaxed);
        if (!same) {
            std::printf("qlistcheck: MISMATCH %s t=%d: the short list (%zu) does not place the objects the full one (%zu) does\n", what, t, l.size(), full.size());
            std::fflush(stdout);
            std::abort();
        }
    }
    bool groupPrevPass(TouchMask mask, int fireHi, const uint16_t* fireB, float lockPrev, int t1, double pxPrev) {
        const bool quiet = g_dynDbg == -1 && g_shiftDbgUid < 0 && !g_shiftStat;
        if (objs.empty() || (!anyTrig && !anyAuto) || !quiet) return false;
        if (lockMover.size() != objs.size()) prepareLockMover();
        const uint64_t pe = pureEpoch; const int pt = pureT; const std::vector<int> pf = pureFire;
        pureEpoch = seekEpoch; pureT = t1; pureFire.assign(g_autoTrig.size(), 0);
        for (size_t k = 0; k < g_autoTrig.size(); ++k) pureFire[k] = g_autoTrig[k].fireT;
        applyTriggersImpl(mask, fireHi, fireB, lockPrev, t1, pxPrev, true);
        gpPending = true;
        gpCx.resize(objs.size()); gpCy.resize(objs.size());
        forEachNonPure([&](size_t i) { gpCx[i] = (double)objs[i].cx; gpCy[i] = (double)objs[i].cy; });
        pureEpoch = pe; pureT = pt; pureFire = pf;
        return true;
    }
    bool gpPending = false;
    void groupPrevApply() {
        gpPending = false;
        if (!lastStep1) return;
        forEachNonPure([&](size_t i) {
            if (i >= gpCx.size()) return;
            objs[i].dcx = (double)objs[i].cx - gpCx[i];
            objs[i].dcy = (double)objs[i].cy - gpCy[i];
            objs[i].pcy = (float)gpCy[i];
        });
    }

    size_t size() const { return objs.size(); }

    uint64_t seekEpoch = 0;
    uint64_t pureEpoch = ~0ull;
    int pureT = -1;
    std::vector<int> pureFire;
    bool isPure(size_t i) const {

        return isPureButSupply(i) && !(g_supplyOnHook && i < samples.size() && (samples[i].size() <= 1 || togRec(i)));
    }

    std::vector<uint8_t> togCtl;
    bool togRec(size_t i) const { return i < togCtl.size() && togCtl[i] && i < samples.size() && samples[i].size() > 1; }

    void supplyOnRead(size_t i) {
        int so = 0;
        if (objs[i].uid < 0 || !g_supplyOnHook(objs[i].uid, so)) return;
        const uint8_t v = (uint8_t)((so && !(bucket[i] == NEAR && objs[i].type != 0 && objs[i].hw <= 0.f && objs[i].hh <= 0.f)) ? 1 : 0);
        on[i] = v;
        objs[i].recOn = v;
        objs[i].onNew = 0; objs[i].onPrev = 1;
        objs[i].pendOff = 0;
    }
    bool isPureButSupply(size_t i) const {
        return !trigMask[i]
            && !(i < onEv.size() && !onEv[i].empty())
            && !(i < formula.size() && formula[i])
            && !(i < autoLockTrig.size() && autoLockTrig[i] >= 0)

            && !(i < rigTail.size() && rigTail[i].lockB >= 0)
            && !(i < tailOnBox.size() && tailOnBox[i])

            && !(i < areaArmed.size() && areaArmed[i])
            && !(i < areaAdd.size() && areaAdd[i])

            && !(i < disarmDep.size() && disarmDep[i])

            && !(i < armDep.size() && armDep[i]);
    }

    std::vector<uint8_t> armDep;

    std::vector<std::vector<uint32_t>> byBucket;
    size_t byBucketN = (size_t)-1;
    bool anyUidM1 = false;
    size_t nNonPure = 0;
    std::unordered_map<int, uint32_t> uidIdx;
    void rebuildBuckets() {
        uidIdx.clear();
        for (size_t i = 0; i < objs.size(); ++i) if (objs[i].uid >= 0) uidIdx[objs[i].uid] = (uint32_t)i;
        byBucket.assign(8, {});
        for (size_t i = 0; i < objs.size() && i < bucket.size(); ++i)
            if (bucket[i] < byBucket.size())
                byBucket[bucket[i]].push_back((uint32_t)i);
        anyUidM1 = false;
        for (const Obj& o : objs) anyUidM1 |= (o.uid == -1);
        nNonPure = 0;
        for (size_t i = 0; i < objs.size(); ++i) nNonPure += !isPure(i);
        byBucketN = objs.size();
    }

    static constexpr size_t kParMin = 512, kParRun = 64;

    template <class F> void forRunsN(bool par, size_t work, size_t n, F&& body) {
        if (!par || !g_dynParTasks || work < kParMin) { body((size_t)0, n); return; }
        g_dynParTasks((n + kParRun - 1) / kParRun, [&](size_t k) {
            body(k * kParRun, std::min(n, (k + 1) * kParRun));
        });
    }
    template <class F> void forRuns(bool par, size_t work, F&& body) {
        forRunsN(par, work, objs.size(), std::forward<F>(body));
    }
    IncState inc;

    std::vector<double> advFollowX;
    bool anyAdvFollow = false;

    void placeAdvFollow() {
        if (!anyAdvFollow) return;
        for (size_t i = 0; i < objs.size() && i < advFollowX.size(); ++i)
            if (advFollowX[i] > -1e29 && areaPxPrev >= advFollowX[i]) objs[i].cx = (float)areaPxPrev;
    }
    void applyTriggers(TouchMask mask, int fireHi, const uint16_t* fireB,
                       float lockOff, int t, double px = 0.0) {
        applyTriggersBase(mask, fireHi, fireB, lockOff, t, px);
        placeAdvFollow();
    }

    bool chkPlainArm = false;
    void applyTriggersBase(TouchMask mask, int fireHi, const uint16_t* fireB,
                           float lockOff, int t, double px = 0.0) {
        if (!g_incCheck || !inc.valid || inc.gen != g_dynPlaceGen || byBucketN != objs.size()) {
            applyTriggersImpl(mask, fireHi, fireB, lockOff, t, px, true);
            return;
        }

        if (chkT == t) {

            chkT = INT_MIN;
            IncSnap a, b;
            applyTriggersImpl(mask, fireHi, fireB, lockOff, t, px, true);
            incTake(a);
            incPut(chkPre);
            seekFull(t, false, true, g_dynDbg == -1 && !anyUidM1);
            chkPlainArm = true;
            applyTriggersImpl(mask, fireHi, fireB, lockOff, t, px, false);
            chkPlainArm = false;
            incTake(b);
            ++g_incStats.checked;
            g_incStats.mismatch += (long long)incDiff(a, b, "seek+applyTriggers", t);
            return;
        }
        IncSnap pre, a, b;
        incTake(pre);
        applyTriggersImpl(mask, fireHi, fireB, lockOff, t, px, true);
        incTake(a);
        incPut(pre);
        chkPlainArm = true;
        applyTriggersImpl(mask, fireHi, fireB, lockOff, t, px, false);
        chkPlainArm = false;
        incTake(b);
        ++g_incStats.checked;
        g_incStats.mismatch += (long long)incDiff(a, b, "applyTriggers", t);
    }

    FireReadSet* fireSink = nullptr;
    std::vector<uint8_t> tickTrack;
    long long tickTrackGen = -1;
    template <class F> void setTickTrack(F&& stays, long long gen) {
        tickTrack.assign(objs.size(), 0);
        bool lockIn = false;
        for (size_t i = 0; i < objs.size(); ++i)
            if (stays(objs[i].uid)) { tickTrack[i] = 1; if (i < autoLockTrig.size() && autoLockTrig[i] >= 0) lockIn = true; }
        if (lockIn) for (size_t i = 0; i < objs.size() && i < autoLockTrig.size(); ++i) if (autoLockTrig[i] >= 0) tickTrack[i] = 1;
        tickTrackGen = gen;
    }

    mutable std::vector<uint32_t> udPlaced, udExam, udRead; mutable std::vector<uint8_t> udCat; uint32_t udCall = 0;
    void udNext() {
        const size_t n = objs.size();
        if (udCall != 0 && udPlaced.size() == n) {
            g_udStats.calls.fetch_add(1, std::memory_order_relaxed);
            long long pl[8] = {}, un[8] = {}, ux[8] = {}, lp = 0, lu = 0, lx = 0;
            for (size_t i = 0; i < n; ++i) {
                if (udPlaced[i] != udCall) continue;
                const int c = udCat[i] & 7; const bool lk = i < autoLockTrig.size() && autoLockTrig[i] >= 0;
                const bool rd = udRead[i] == udCall, ex = udExam[i] == udCall;
                ++pl[c]; if (!rd) ++un[c]; if (!ex) ++ux[c];
                if (lk) { ++lp; if (!rd) ++lu; if (!ex) ++lx; }
            }
            for (int c = 0; c < 8; ++c) { g_udStats.placed[c].fetch_add(pl[c], std::memory_order_relaxed); g_udStats.unread[c].fetch_add(un[c], std::memory_order_relaxed); g_udStats.unexamined[c].fetch_add(ux[c], std::memory_order_relaxed); }
            g_udStats.lockPlaced.fetch_add(lp, std::memory_order_relaxed); g_udStats.lockUnread.fetch_add(lu, std::memory_order_relaxed); g_udStats.lockUnexamined.fetch_add(lx, std::memory_order_relaxed);
        }
        if (udPlaced.size() != n) { udPlaced.assign(n, 0); udExam.assign(n, 0); udRead.assign(n, 0); udCat.assign(n, 0); udCall = 0; }
        ++udCall;
    }
    struct UdExit { uint8_t* dst; const int& cat; ~UdExit() { if (dst) *dst = (uint8_t)cat; } };
    void applyTriggersImpl(TouchMask mask, int fireHiRaw, const uint16_t* fireBRaw,
                           float lockOff, int t, double px, bool lists) {
        ++applyImplCalls;
        if (!anyTrig && !anyAuto) return;
        if (g_unreadDiag) udNext();

        if (lockMover.size() != objs.size()) prepareLockMover();

        const bool quiet = g_dynDbg == -1 && g_shiftDbgUid < 0 && !g_shiftStat;
        bool samePure = quiet && pureEpoch == seekEpoch && pureT == t
                        && pureFire.size() == g_autoTrig.size();
        for (size_t k = 0; samePure && k < g_autoTrig.size(); ++k)
            samePure = (pureFire[k] == g_autoTrig[k].fireT);
        if (!samePure) {
            pureEpoch = seekEpoch;
            pureT = t;
            pureFire.resize(g_autoTrig.size());
            for (size_t k = 0; k < g_autoTrig.size(); ++k)
                pureFire[k] = g_autoTrig[k].fireT;
        }

        const bool par = quiet && !anyUidM1 && byBucketN == objs.size();

        const std::vector<uint32_t>* idxs = nullptr;
        if (lists && quiet && inc.valid && inc.gen == g_dynPlaceGen && byBucketN == objs.size())
            idxs = samePure ? ((sq.active && sq.walkOn) ? &sq.walk : &inc.nonPure) : incAtFirstList(t);
        else if (!samePure && inc.valid && inc.gen == g_dynPlaceGen && !chkPlainArm) {
            incNotedPlaced(t);
            incPSyncAll();
        }
        if (idxs) { ++g_incStats.atLists; g_incStats.atListObjs += (long long)idxs->size(); }
        else ++g_incStats.atFull;
        const bool sqPass = sq.active;
        auto place = [&](size_t b, size_t e, bool lockPass) {
        for (size_t kk = b; kk < e; ++kk) {
            const size_t i = idxs ? (size_t)(*idxs)[kk] : kk;
            if (sqPass && sq.skip[i]) { if (g_atDiag) g_atdStats.n[0].fetch_add(1, std::memory_order_relaxed); continue; }
            if (samePure && isPure(i)) { if (g_atDiag) g_atdStats.n[0].fetch_add(1, std::memory_order_relaxed); continue; }
            if (par && lockPass != (i < autoLockTrig.size() && autoLockTrig[i] >= 0)) {
                if (g_atDiag) g_atdStats.n[0].fetch_add(1, std::memory_order_relaxed);
                continue;
            }
            int atCat = 6; AtDiagScope atScope(g_atDiag, atCat);
            if (g_unreadDiag && i < udPlaced.size()) udPlaced[i] = udCall;
            UdExit udExit{g_unreadDiag && i < udCat.size() ? &udCat[i] : nullptr, atCat};

            FireReadSet* const rdSink = (fireSink && (fireSink->everyObject || i >= tickTrack.size() || tickTrack[i])) ? fireSink : nullptr;
            const FireTicks fireB(fireBRaw, rdSink);
            const FireHi fireHi{fireHiRaw, rdSink};
            const TouchMask m = trigMask[i];

            if (i < formula.size() && formula[i]
                && !(formula[i] == 2 && trigRecFire[i] >= 0)
                && !samples[i].empty()) {

                const long long lockReach = (g_recProvGiven && g_recProvRec >= 0) ? (long long)g_recProvReach
                                                                                  : (long long)samples[i].back().t;
                const bool lockObj = i < formulaLock.size() && formulaLock[i];
                const bool lockRead = lockObj && t <= lockReach;

                const bool noFormula = formulaGoneFor(objs[i].uid);
                if (g_e9cOn && noFormula) e9cMark(g_e9cGoneTouch, objs[i].uid);
                if (noFormula || formulaRecProvOk(t) || lockRead) {
                    bool agree = true;
                    for (int b = 0; b < kTouchBits && agree && !noFormula; ++b) {
                        if (!(m & touchBit(b))) continue;
                        const int rec = g_touchRecEntry[(size_t)b];
                        const bool st = fireB && (mask & touchBit(b));
                        if (st) agree = rec >= 0 && (int)fireB[b] == rec;

                        else agree = !(rec >= 0 && ((rec < t)));
                    }
                    if (agree) {

                        const auto& sm = samples[i];
                        auto recAt = [&](int tt, double& rx, double& ry) {
                            size_t lo = 0, hi = sm.size();
                            while (lo + 1 < hi) {
                                const size_t md = (lo + hi) / 2;
                                if (sm[md].t <= tt) lo = md; else hi = md;
                            }
                            const DynSample& s = sm[lo];
                            rx = s.cx; ry = s.cy;
                            if (s.t < tt && lo + 1 < sm.size() && sm[lo + 1].t - s.t <= kRecInterpGap
                                && !recStallGap(sm, lo)) {
                                const DynSample& n = sm[lo + 1];
                                const double u = (double)(tt - s.t) / (double)(n.t - s.t);
                                rx = (double)s.cx + u * ((double)n.cx - (double)s.cx);
                                ry = (double)s.cy + u * ((double)n.cy - (double)s.cy);
                            }
                        };
                        double rx = 0.0, ry = 0.0, px = 0.0, py = 0.0;

                        const int lag = lockObj ? 1 : 0;
                        recAt(t - lag, rx, ry);
                        recAt(t - 1 - lag, px, py);
                        objs[i].cx = (float)rx;
                        objs[i].cy = (float)ry;
                        objs[i].dcy = ry - py;
                        if (g_dynDbg == objs[i].uid || g_dynDbg == -3)
                            std::printf("frec: uid=%d t=%d cx=%.3f cy=%.4f dcy=%+.4f\n",
                                        objs[i].uid, t, rx, ry, ry - py);
                        g_formulaRecHit.fetch_add(1, std::memory_order_relaxed);
                        atCat = 1;
                        continue;
                    }
                    g_formulaRecMiss.fetch_add(1, std::memory_order_relaxed);
                }
                if (g_e9cOn) e9cMark(g_e9cPlacedTouch, objs[i].uid);
                const DynSample& s0 = samples[i][0];
                int fb = -1;
                const TouchMask mm = m & mask;
                if (fireB && mm.any())
                    for (int b = 0; b < kTouchBits; ++b)
                        if (mm.test(b))
                            fb = std::max(fb, (int)fireB[b]);
                const int aa0 = autoAnchor[i];
                const int ft0 = (aa0 >= 0 && (size_t)aa0 < g_autoTrig.size())
                                ? autoFireT(aa0, mask, fireB) : -1;

                auto stopTick = [&](int mover) -> int {
                    int st = 1 << 30;
                    if (mover == 0 || !fireB) return st;
                    const int nb = std::min((int)g_touchStops.size(), kTouchBits);
                    for (int b = 0; b < nb; ++b) {
                        if (!mask.test(b)) continue;

                        for (const int s : g_touchStops[(size_t)b])
                            if (s == mover)
                                st = std::min(st, (int)fireB[b] + (0));
                    }
                    return st;
                };
                auto plainAt = [&](int tt, double& ox, double& oy) {
                    ox = 0.0; oy = 0.0;

                    if (fireB)
                        for (const AutoPart& p : touchParts[i]) {
                            if (p.tmode) continue;
                            if (!mm.test(p.trig)) continue;

                            const int f = (int)fireB[p.trig] + (p.lag);
                            const int te = std::min(tt, stopTick(p.mover));
                            if (te <= f) continue;
                            const double e = p.dur > 0.0
                                ? gdEase(p.ease, p.erate,
                                         (double)(te - (f + 1)) / p.dur)
                                : 1.0;
                            ox += p.dx * e; oy += p.dy * e;
                        }
                    if (ft0 >= 0) {
                        int te = std::min(tt, stopTick(g_autoTrig[(size_t)aa0].uid));
                        te = std::min(te, autoStopT(aa0));
                        if (te >= ft0) {
                            const double e = autoDur[i] > 0.0
                                ? gdEase(autoEase[i], autoErate[i],
                                         (double)(te - ft0) / autoDur[i])
                                : instantE(te, ft0);
                            ox += autoDx[i] * e; oy += autoDy[i] * e;
                        }
                    }
                };
                auto targetAt = [&](int tt, double& ox, double& oy) {
                    plainAt(tt, ox, oy);
                    if (!fireB) return;
                    struct TP { int f; const AutoPart* p; double ddx, ddy; };
                    TP tp[8];
                    int n = 0;
                    for (const AutoPart& p : touchParts[i])
                        if (p.tmode && mm.test(p.trig) && n < 8)
                            tp[n++] = {(int)fireB[p.trig] + (p.lag), &p,
                                       0.0, 0.0};
                    std::sort(tp, tp + n, [](const TP& a, const TP& b) { return a.f < b.f; });
                    auto contrib = [&](const TP& q, int at, double& cx, double& cy) {
                        cx = 0.0; cy = 0.0;
                        if (at <= q.f || q.p->dur <= 0.0) return;
                        const double e = gdEase(q.p->ease, q.p->erate,
                                                (double)(at - (q.f + 1)) / q.p->dur);
                        cx = q.ddx * e; cy = q.ddy * e;
                    };
                    for (int k = 0; k < n; ++k) {

                        const int s = tp[k].f + (0);
                        double bx = 0.0, by = 0.0;
                        plainAt(s, bx, by);
                        for (int j = 0; j < k; ++j) {
                            double cx, cy;
                            contrib(tp[j], s, cx, cy);
                            bx += cx; by += cy;
                        }
                        const int md = tp[k].p->tmode;
                        tp[k].ddx = (md == 3) ? 0.0 : (double)tp[k].p->tdx - bx;
                        tp[k].ddy = (md == 2) ? 0.0 : (double)tp[k].p->tdy - by;
                    }
                    for (int k = 0; k < n; ++k) {
                        double cx, cy;
                        contrib(tp[k], tt, cx, cy);
                        ox += cx; oy += cy;
                    }
                };
                const bool perBox = !touchParts[i].empty();
                auto offsetAt = [&](int tt, double& ox, double& oy) {
                    if (perBox) { targetAt(tt, ox, oy); return; }
                    ox = 0.0; oy = 0.0;

                    if (fb >= 0 && tt > fb) {
                        const double e = trigDur[i] > 0.0
                            ? gdEase(trigEase[i], trigErate[i],
                                     (double)(tt - (fb + 1)) / trigDur[i])
                            : 1.0;
                        ox += trigDx[i] * e; oy += trigDy[i] * e;
                    }

                    if (ft0 >= 0 && tt >= ft0) {
                        const int te = std::min(tt, autoStopT(aa0));
                        const double e = autoDur[i] > 0.0
                            ? gdEase(autoEase[i], autoErate[i],
                                     (double)(te - ft0) / autoDur[i])
                            : instantE(te, ft0);
                        if (te >= ft0) { ox += autoDx[i] * e; oy += autoDy[i] * e; }
                    }
                };
                double fx = 0.0, fy = 0.0, px1 = 0.0, py1 = 0.0;
                offsetAt(t, fx, fy);
                offsetAt(t - 1, px1, py1);
                if (g_dynDbg == objs[i].uid)
                    std::printf("formdbg t=%d uid=%d perBox=%d fb=%d ft0=%d "
                                "autoDur=%.2f autoDy=%.1f trigDur=%.2f fy=%.3f "
                                "base=%.3f -> %.3f\n",
                                t, objs[i].uid, perBox ? 1 : 0, fb, ft0,
                                autoDur[i], autoDy[i], trigDur[i], fy,
                                (double)s0.cy, (double)s0.cy + fy);
                const double ncy = (double)s0.cy + fy;

                objs[i].dcy = fy - py1;

                const bool locked = (g_lockBox >= 0 && i < touchLock.size()
                                     && touchLock[i] > 0.0
                                     && mask.test(g_lockBox));
                if (locked) objs[i].cx = (double)s0.cx + fx + (double)lockOff;

                else if (formula[i] == 2) objs[i].cx = (double)s0.cx + fx;
                objs[i].cy = ncy;
                carryTpY(i, ncy - (double)baseCy[i]);

                if (formula[i] == 2 && objs[i].slope) {
                    const double dy = ncy - (double)baseCy[i];
                    objs[i].sy0 = (double)baseSy0[i] + dy;
                    objs[i].sy1 = (double)baseSy1[i] + dy;
                }

                if (objs[i].uid == g_dynDbg || g_dynDbg == -3)
                    std::printf("fdrv: uid=%d t=%d box=%d autoFireT=%d "
                                "base=%.3f lock=%d off=%.3f cx=%.3f "
                                "fy=%+.4f dcy=%+.4f -> cy=%.4f\n",
                                objs[i].uid, t, fb, ft0, (double)s0.cy,
                                locked ? 1 : 0, (double)lockOff, objs[i].cx,
                                fy, fy - py1, ncy);
                atCat = 2;
                continue;
            }
            const int aA = m ? -1 : autoAnchor[i];

            if (!m && aA < 0) {
                double ahw = objs[i].hw, ahh = objs[i].hh, arot = std::nan("");
                if (areaPlace(i, objs[i].cx, objs[i].cy, &ahw, &ahh, &arot)) {
                    if (!std::isnan(arot)) {
                        objs[i].hw = ahw;
                        objs[i].hh = ahh;
                        recEndAxis(i, arot);
                    }
                    if (g_supplyOnHook && togRec(i)) supplyOnRead(i);
                    atCat = 3;
                    continue;
                }
            }
            if (!m && aA < 0 && g_supplyOnHook && togRec(i)) { atCat = 4; supplyOnRead(i); continue; }
            if (!m && aA < 0 && g_supplyOnHook && !gdev::g_supplyEventUids.empty() && objs[i].uid >= 0 && gdev::g_supplyEventUids.count(objs[i].uid) && i < samples.size() && samples[i].size() == 1) {

                int so = 0;
                if (g_supplyOnHook(objs[i].uid, so)) {
                    on[i] = (uint8_t)(so ? 1 : 0);
                    objs[i].recOn = (uint8_t)(so ? 1 : 0);
                    objs[i].onNew = 0; objs[i].onPrev = 1;
                    objs[i].pendOff = 0;
                }
                atCat = 4;
                continue;
            }
            if ((!m && aA < 0) || samples[i].empty()) { atCat = 5; continue; }
            const auto& sm = samples[i];
            const DynSample& s0 = sm[0];
            double cx = s0.cx, cy = s0.cy, hw = s0.hw, hh = s0.hh;
            uint8_t onv = s0.on;
            uint8_t onPrevV = 1;
            uint8_t onNewV = 0;
            float rotv = s0.rot;

            bool partsTail = false;
            double tailCx = 0.0, tailCy = 0.0, tailLastDx = 0.0, tailLastDy = 0.0;
            bool rigTailed = false;

            bool fired; int anchor, recAnchor; float fdx, fdy;
            double fdur; int lat, fease; double ferate;

            int shiftUsed = 0;
            int mixedD = 0, mixedFb = -1;
            if (m) {
                fired = (mask & m).any();
                anchor = fireHi; recAnchor = trigRecFire[i];
                fdx = trigDx[i]; fdy = trigDy[i];

                fdur = trigDur[i]; lat = 1;
                fease = trigEase[i]; ferate = trigErate[i];

                if (trigRecFire[i] >= 0) {
                    if (g_recPhase & m) fired = true;

                    const bool lead = i < touchLeads.size() && touchLeads[i];
                    if (autoAnchor[i] >= 0
                        || (((i < recSelfFire.size() && recSelfFire[i]) || lead)
                            && t >= trigRecFire[i])
                        || (i < recAuto.size() && recAuto[i]))
                        fired = true;
                    anchor = recAnchor; lat = 0;

                    if (fireB && autoAnchor[i] < 0
                        && !(i < recAuto.size() && recAuto[i])
                        && !(i < autoReach.size() && autoReach[i])
                        && !lead
                        && !(g_recPhase & m)) {
                        int fb = -1, fbBox = -1;
                        const TouchMask mm = m & mask;
                        if (mm.any()) for (int b = 0; b < kTouchBits; ++b)
                            if (mm.test(b) && (int)fireB[b] > fb) {
                                fb = (int)fireB[b];
                                fbBox = b;
                            }

                        const int boxEntry =
                            (fbBox >= 0 && (size_t)fbBox < boxRecEntry.size())
                                ? boxRecEntry[(size_t)fbBox] : -1;

                        const bool ownClock =
                            fbBox >= 0 && i < recOwnMove.size() && recOwnMove[i] >= 0
                            && (g_recTouchBit[(size_t)fbBox] <= 0 || recOwnMove[i] < g_recTouchBit[(size_t)fbBox]);
                        if (fb >= 0 && (long long)fb >= g_touchRetimeFrom && !ownClock)
                            anchor = (boxEntry >= 0)
                                ? fb + (trigRecFire[i] - boxEntry)
                                : fb + kTouchRetimeLat
                                      + ((i < recLag.size())
                                             ? std::max(0, recLag[i] - 1) : 0);
                    }

                    if (g_touchRetimeMixed && fireB && g_recTouchEnteredGiven && autoAnchor[i] < 0
                        && !(i < recAuto.size() && recAuto[i]) && i < autoReach.size() && autoReach[i]
                        && !lead && !(g_recPhase & m)) {
                        int fb2 = -1, fbBox2 = -1;
                        const TouchMask mm2 = m & mask;
                        if (mm2.any()) for (int b = 0; b < kTouchBits; ++b)
                            if (mm2.test(b) && (int)fireB[b] > fb2) { fb2 = (int)fireB[b]; fbBox2 = b; }
                        if (fbBox2 >= 0 && fb2 >= 0 && g_recOwnEntry[(size_t)fbBox2] > 0) {
                            mixedD = fb2 - g_recOwnEntry[(size_t)fbBox2];
                            mixedFb = fb2;
                            g_mixedEvals.fetch_add(1, std::memory_order_relaxed);
                            if (mixedD != 0) {
                                std::lock_guard<std::mutex> lk(g_mixedMu);
                                MixedStat& ms = g_mixedStat[objs[i].uid];
                                if (ms.shifted++ == 0) { ms.firstT = t; ms.gap = mixedD; }
                            }
                            if (g_dynDbg == objs[i].uid && mixedD != 0)
                                std::printf("mixed uid=%d t=%d box=%d stateEntry=%d recEntry=%d shift=%d\n", objs[i].uid, t, fbBox2, fb2, g_recOwnEntry[(size_t)fbBox2], mixedD);
                        }
                    }
                }
            } else {
                const int f = autoFireT(aA, mask, fireB);
                fired = (f >= 0 && f <= t);
                anchor = f;
                recAnchor = trigRecFire[i]
                    - (i < autoLag.size() ? autoLag[i] : recLag[i]);

                if (f >= 0 && i < anchorUnrec.size() && anchorUnrec[i])
                    recAnchor = f;

                else if (i < recAnchorX.size() && recAnchorX[i] >= 0)
                    recAnchor = recAnchorX[i];
                fdx = autoDx[i]; fdy = autoDy[i];
                fdur = autoDur[i]; lat = 0;
                fease = autoEase[i]; ferate = autoErate[i];
            }

            if (g_shiftStat && fired) {
                if (shiftSaid.size() != objs.size())
                    shiftSaid.assign(objs.size(), 0);
                if (!(shiftSaid[i] & 4)) {
                    shiftSaid[i] |= 4;
                    std::printf("shiftres: uid=%d bucket=%d branch=%s anchor=%d "
                                "recFire=%d recLag=%d shift=%d ease=%d "
                                "rate=%.3f dur=%.3f dx=%.3f dy=%.3f t=%d\n",
                                objs[i].uid, (int)bucket[i],
                                m ? "touch" : "auto", anchor, trigRecFire[i],
                                (i < recLag.size() ? recLag[i] : -1),
                                (anchor >= 0 ? anchor - recAnchor : 0),
                                fease, ferate, fdur, (double)fdx, (double)fdy,
                                t);
                }
            }
            if (fired) {

                bool nearBox = false;
                if (m && (mask & m)) {

                    const TouchMask touched = mask & m;
                    for (int b = 0; b < kTouchBits; ++b)
                        if (touched.test(b)
                            && std::fabs((double)g_touchBoxU[b]
                                         - (double)objs[i].cx) < 400.0) {
                            nearBox = true;
                            break;
                        }
                }

                const bool recAutoObj = m && i < recAuto.size()
                                        && recAuto[i] != 0;
                const bool ownTouch = m && (mask & m) && nearBox
                    && trigRecFire[i] >= 0
                    && !recAutoObj && autoAnchor[i] >= 0
                    && fireHi > recAnchor + 8;
                if (trigRecFire[i] >= 0 && !autoClosed[i]) {
                    const int shift = (anchor >= 0) ? (anchor - recAnchor) : 0;
                    shiftUsed = shift;
                    int tt = t - shift;
                    if (mixedD != 0 && t >= mixedFb) tt = t - mixedD;

                    if (ownTouch && tt > fireHi) {
                        const int hold = 60;
                        tt = (t - shift > fireHi + hold) ? (tt - hold) : fireHi;
                    } else if (recAutoObj && (mask & m)) {

                        int delay = 0;
                        for (const AutoPart& p : touchParts[i]) {
                            if (p.dy <= 0.f) continue;
                            if (!mask.test(p.trig)) continue;
                            const int F = g_touchFireT[p.trig & (kTouchBits - 1)];
                            if (F < 0 || t <= F) continue;
                            if (std::fabs((double)g_touchBoxU[p.trig & (kTouchBits - 1)]
                                          - (double)objs[i].cx) >= 400.0)
                                continue;
                            if (g_dynDbg == objs[i].uid)
                                std::printf("holddbg t=%d uid=%d box=%d F=%d recAnchor=%d recFire=%d dy=%.3f add=%d\n",
                                            t, objs[i].uid, p.trig, F, recAnchor, trigRecFire[i], (double)p.dy,
                                            std::min(60, t - F));

                            if (trigRecFire[i] >= 0 && std::abs(F - recAnchor) <= 16)
                                continue;

                            if (g_recTouchGiven) reachHit(reachc::holdrecboxasked);
                            if (g_holdRecBox && g_recTouchGiven && formulaRecProvOk(t)
                                && slamBoxRecorded(g_recTouchBit, p.trig & (kTouchBits - 1), F)) {
                                g_statHoldRecBoxHits.fetch_add(1, std::memory_order_relaxed);
                                continue;
                            }
                            delay += std::min(60, t - F);
                        }
                        tt -= delay;
                    }

                    if (g_shiftDbgUid >= 0 && objs[i].uid == g_shiftDbgUid
                        && !g_shiftDbgDone) {
                        g_shiftDbgDone = true;
                        std::printf("shiftdbg: uid=%d anchor=%d recAnchor=%d "
                                    "shift=%d t=%d tt=%d touch=%d\n",
                                    objs[i].uid, anchor, recAnchor, shift, t,
                                    tt, m ? 1 : 0);
                    }

                    size_t lo = 0, hi = sm.size();
                    while (lo + 1 < hi) {
                        const size_t mid = (lo + hi) / 2;
                        if (sm[mid].t <= tt) lo = mid; else hi = mid;
                    }
                    const DynSample& s = sm[lo];
                    cx = s.cx; cy = s.cy; hw = s.hw; hh = s.hh; onv = (i < tgMv.size() && tgMv[i]) ? recOnAtTick(sm, t) : recOnAt(sm, lo, tt);
                    rotv = s.rot;

                    if (i < extOk.size() && extOk[i] && lo + 1 == sm.size() && tt > s.t) {
                        const float k = (float)std::min(tt - s.t, extCap[i]);
                        cx = s.cx + extVx[i] * k;
                        cy = s.cy + extVy[i] * k;
                    }

                    const bool leadingGap = m
                                            && trigRecFire[i] >= 0
                                            && tt < trigRecFire[i];

                    if (lo + 1 < sm.size() && !leadingGap && !recStallGap(sm, lo)) {
                        const DynSample& n = sm[lo + 1];
                        const int span = n.t - s.t;
                        if (span > 0 && tt > s.t) {
                            const double u = (double)(tt - s.t) / (double)span;
                            const auto lerp = [u](float a, float b) {
                                const double d = (double)b - (double)a;
                                return std::fabs(d) < 2.0 * kRecEps
                                           ? (float)((double)a + d * u) : a;
                            };
                            cx = lerp(s.cx, n.cx);
                            cy = lerp(s.cy, n.cy);
                            rotv = lerp(s.rot, n.rot);
                        }
                    }
                    if (lo + 1 < sm.size() && !leadingGap && tt > s.t && recSizeGapOk(sm, lo)) {
                        const DynSample& n = sm[lo + 1];
                        const double u = (double)(tt - s.t) / (double)(n.t - s.t);
                        hw = recSizeLerp(s.hw, n.hw, u);
                        hh = recSizeLerp(s.hh, n.hh, u);
                    }

                    double bdx = fdx, bdy = fdy, bdur = fdur;
                    int bease = fease; double berate = ferate;
                    if (recAutoObj) {
                        bdur = 0.0;
                        const double dirY = (double)s.cy - (double)s0.cy;
                        float best = 0.f;
                        for (const AutoPart& p : touchParts[i])
                            if ((double)p.dy * dirY > 0.0
                                && std::fabs(p.dy) > best) {
                                best = std::fabs(p.dy);
                                bdx = p.dx; bdy = p.dy; bdur = p.dur;
                                bease = p.ease; berate = p.erate;
                            }
                    }

                    bool partsDone = false;

                    const bool ctlTail = m && !(mask & m).any() && fdx == 0.f
                                         && fdy == 0.f && autoParts[i].empty() && i < partsAny.size()
                                         && !partsAny[i].empty();
                    if (lo + 1 == sm.size() && tt > s.t && !recAutoObj
                        && (autoParts[i].size() >= 2 || ctlTail)
                        && !(i < rotSplit.size() && rotSplit[i])) {
                        const int tEnd = s.t + (t - tt);
                        if (ctlTail) { cx = s.cx; cy = s.cy; }
                        const bool fromLast = (double)s.cx == cx && (double)s.cy == cy;
                        for (const AutoPart& p : (ctlTail ? partsAny[i] : autoParts[i])) {
                            const int f = autoFireT(p.trig, mask, fireB);
                            if (f < 0) continue;
                            auto eAt = [&](int tk) {
                                if (tk < f) return 0.0;
                                return p.dur > 0.0
                                    ? gdEase(p.ease, p.erate, (double)(tk - f) / p.dur)
                                    : instantE(tk, f);
                            };
                            const double de = eAt(t) - eAt(tEnd);
                            cx += p.dx * de;
                            cy += p.dy * de;
                            {
                                const double dl = eAt(tEnd) - eAt(tEnd - 1);
                                tailLastDx += p.dx * dl;
                                tailLastDy += p.dy * dl;
                            }
                        }
                        partsDone = true;
                        if (fromLast) { partsTail = true; tailCx = cx; tailCy = cy; }
                    }
                    if (!partsDone && lo + 1 == sm.size() && tt > s.t && bdur > 0) {
                        const double full = std::hypot((double)bdx, (double)bdy);
                        const double done = std::hypot((double)s.cx - (double)s0.cx,
                                                       (double)s.cy - (double)s0.cy);
                        if (full > 0.5 && done < full - 0.5) {
                            auto ease = [&](double u) {
                                return gdEase(bease, berate, u);
                            };
                            const double uEnd =
                                (double)(s.t - recAnchor) / bdur;
                            const double uNow =
                                (double)(tt - recAnchor) / bdur;

                            const double eEnd = ease(uEnd);
                            if (eEnd < 0.999) {
                                const double de =
                                    (ease(uNow) - eEnd) / (1.0 - eEnd);
                                cx += ((double)s0.cx + (double)bdx - (double)s.cx) * de;
                                cy += ((double)s0.cy + (double)bdy - (double)s.cy) * de;
                            }
                        }
                    }

                    if (i < rigTail.size() && !rigTail[i].x.empty()
                        && lo + 1 == sm.size() && tt > s.t && rigTail[i].t0 == s.t) {
                        const RigTail& R = rigTail[i];
                        const size_t k = std::min((size_t)(tt - R.t0), R.x.size() - 1);
                        cx = R.x[k]; cy = R.y[k]; rotv = R.r[k];
                        if (tt >= R.lockA && tt <= R.lockB) cx += px - xRefAt(tt);
                        rigTailed = true;
                        partsTail = false;
                        recEndAxis(i, (double)rotv);
                        if (objs[i].obbOk) {
                            hw = objs[i].bhw * std::fabs(objs[i].bc) + objs[i].bhh * std::fabs(objs[i].bs);
                            hh = objs[i].bhw * std::fabs(objs[i].bs) + objs[i].bhh * std::fabs(objs[i].bc);
                        }
                    }

                    if (ownTouch) {
                        double u = 1.0;
                        if (fdur > 0) u = (double)(t - fireHi - 5) / fdur;
                        if (u > 0.0) {
                            const double e = gdEase(fease, ferate, u);
                            cx += fdx * e;
                            cy += fdy * e;
                        }
                    } else if (recAutoObj && (mask & m)) {

                        int fireMin = 1 << 30;
                        int nHit = 0;
                        for (const AutoPart& q : touchParts[i]) {
                            if (!mask.test(q.trig)) continue;
                            const int Fq = g_touchFireT[q.trig & (kTouchBits - 1)];
                            if (Fq >= 0) { fireMin = std::min(fireMin, Fq); ++nHit; }
                        }
                        for (const AutoPart& p : touchParts[i]) {
                            if (p.dy >= 0.f) continue;
                            if (!mask.test(p.trig)) continue;
                            const int F = g_touchFireT[p.trig & (kTouchBits - 1)];
                            if (F < 0 || t < F + 5) continue;
                            if (std::fabs((double)g_touchBoxU[p.trig & (kTouchBits - 1)]
                                          - (double)objs[i].cx) >= 400.0)
                                continue;

                            const int pb = p.trig & (kTouchBits - 1);
                            const bool dup = (g_recTouchGiven)
                                ? slamBoxRecorded(g_recTouchBit, pb, F)
                                : (trigRecFire[i] >= 0 && nHit == 1 && F == fireMin && std::abs(F - recAnchor) <= 8);
                            if (g_dynDbg == objs[i].uid)
                                std::printf("slamdbg t=%d uid=%d box=%d F=%d recAnchor=%d recFire=%d rec=%d dy=%.3f dedup=%d\n",
                                            t, objs[i].uid, p.trig, F, recAnchor, trigRecFire[i],
                                            g_recTouchBit[(size_t)pb], (double)p.dy, dup ? 1 : 0);
                            if (dup) continue;
                            cx += p.dx;
                            cy += p.dy;
                        }
                    }

                    if (i < rotSplit.size() && rotSplit[i]) {
                        for (const AutoPart& p : autoParts[i]) {
                            const int f = autoFireT(p.trig, mask, fireB);
                            if (f < 0 || t < f) continue;

                            const int te = std::min(t, autoStopT(p.trig));
                            if (te < f) continue;
                            const double e = (p.dur > 0.0)
                                ? gdEase(p.ease, p.erate, (double)(te - f) / p.dur)
                                : instantE(te, f);
                            cx += p.dx * e;
                            cy += p.dy * e;
                        }
                    }

                    if (!rigTailed && aA >= 0 && autoLockTrig[i] >= 0 && autoLockXOnly(i)
                        && autoFireT(autoLockTrig[i], mask, fireB) >= 0) {
                        AutoTrig& A = g_autoTrig[(size_t)autoLockTrig[i]];
                        const int lockT0 = A.fireT - A.delay;
                        int lockEnd = lockT0 + (int)autoLock[i];
                        lockEnd = std::min(lockEnd, autoStopT(autoLockTrig[i]));
                        lockEnd = std::min(lockEnd, touchStopTick(mask, fireB, i < lockMover.size() ? lockMover[i] : A.uid));
                        cx = s0.cx;
                        if (t >= lockT0 && t <= lockEnd) {
                            A.lockWrite(px);
                            cx += (px - A.fireX) * lockMod(A);
                        } else if (t > lockEnd) {
                            cx += (A.lockRead() - A.fireX) * lockMod(A);
                        }
                        addExtraLocks(i, t, px, mask, fireB, cx);
                        if (g_dynDbg == objs[i].uid && (t % 40 == 0))
                            std::printf("lockxdbg t=%d uid=%d lockT0=%d lockEnd=%d fireX=%.3f "
                                        "px=%.3f cx=%.3f\n", t, objs[i].uid, lockT0, lockEnd,
                                        A.fireX, px, cx);
                    }
                    if (g_dynDbg == objs[i].uid && (t % 40 == 0))
                        std::printf("armdbg t=%d uid=%d arm=recording split=%d "
                                    "parts=%zu cx=%.3f cy=%.3f\n",
                                    t, objs[i].uid,
                                    (int)(i < rotSplit.size() ? rotSplit[i] : 0),
                                    autoParts[i].size(), cx, cy);
                } else {

                    if (aA >= 0 && autoLockTrig[i] >= 0
                        && autoFireT(autoLockTrig[i], mask, fireB) >= 0) {
                        AutoTrig& A = g_autoTrig[(size_t)autoLockTrig[i]];

                        const int lockT0 = A.fireT - A.delay;
                        int lockEnd = lockT0 + (int)autoLock[i];

                        lockEnd = std::min(lockEnd, autoStopT(autoLockTrig[i]));

                        lockEnd = std::min(lockEnd, touchStopTick(mask, fireB, i < lockMover.size() ? lockMover[i] : A.uid));
                        if (t >= lockT0 && t <= lockEnd) {
                            A.lockWrite(px);
                            cx += (px - A.fireX) * lockMod(A);
                        } else if (t > lockEnd) {
                            cx += (A.lockRead() - A.fireX) * lockMod(A);
                        }
                        addExtraLocks(i, t, px, mask, fireB, cx);
                    }
                    if (trigRecFire[i] >= 0 && sm.size() > 1) {
                        const int shift = (anchor >= 0) ? (anchor - recAnchor) : 0;
                        const int tt = t - shift;
                        size_t lo = 0, hi = sm.size();
                        while (lo + 1 < hi) {
                            const size_t mid = (lo + hi) / 2;
                            if (sm[mid].t <= tt) lo = mid; else hi = mid;
                        }
                        hw = sm[lo].hw; hh = sm[lo].hh; onv = (i < tgMv.size() && tgMv[i]) ? recOnAtTick(sm, t) : recOnAt(sm, lo, tt);
                        rotv = sm[lo].rot;
                    }
                    if (recAutoObj) {

                        for (const AutoPart& p : touchParts[i]) {
                            if (!mask.test(p.trig)) continue;
                            const int F = g_touchFireT[p.trig & (kTouchBits - 1)];
                            if (F < 0) continue;
                            double u = 1.0;
                            if (p.dur > 0) u = (double)(t - F - 5) / p.dur;
                            if (u <= 0.0) continue;
                            const double e = gdEase(p.ease, p.erate, u);
                            cx += p.dx * e;
                            cy += p.dy * e;
                        }
                    } else if (m || autoParts[i].empty()) {

                        double u = 1.0;
                        if (anchor >= 0 && fdur > 0)
                            u = (double)(t - anchor - lat) / fdur;
                        const double e = gdEase(fease, ferate, u);
                        cx += fdx * e;
                        cy += fdy * e;
                    } else {

                        if (g_dynDbg == objs[i].uid && (t % 40 == 0))
                            for (const AutoPart& p : autoParts[i])
                                std::printf("armdbg   part t=%d uid=%d trig=%d "
                                            "fireT=%d d=(%.1f,%.1f) dur=%.2f\n",
                                            t, objs[i].uid, p.trig,
                                            g_autoTrig[(size_t)p.trig].fireT,
                                            (double)p.dx, (double)p.dy, p.dur);
                        for (const AutoPart& p : autoParts[i]) {
                            const int f = autoFireT(p.trig, mask, fireB);
                            if (f < 0 || t < f) continue;

                            const int te = std::min(t, autoStopT(p.trig));
                            if (te < f) continue;
                            const double e = (p.dur > 0.0)
                                ? gdEase(p.ease, p.erate, (double)(te - f) / p.dur)
                                : instantE(te, f);
                            cx += p.dx * e;
                            cy += p.dy * e;
                        }
                    }

                    if (g_dynDbg == objs[i].uid && (t % 40 == 0))
                        std::printf("armdbg t=%d uid=%d branch=%s m=%u "
                                    "parts=%zu recAutoObj=%d anchor=%d "
                                    "cy=%.3f\n", t, objs[i].uid,
                                    recAutoObj ? "recAuto"
                                        : (m || autoParts[i].empty())
                                            ? "collapsed" : "superpos",
                                    (unsigned)m.word(0), autoParts[i].size(),
                                    (int)recAutoObj, anchor, cy);
                    if (g_dynDbg == objs[i].uid && t == 11720)
                        for (const AutoPart& p : autoParts[i])
                            std::printf("armdbg   part trig=%d uid=%d cx=%.1f "
                                        "fireT=%d d=(%.2f,%.2f) dur=%.1f\n",
                                        p.trig, g_autoTrig[(size_t)p.trig].uid,
                                        g_autoTrig[(size_t)p.trig].cx,
                                        g_autoTrig[(size_t)p.trig].fireT,
                                        p.dx, p.dy, p.dur);
                }
            }

            if (g_shiftDbgUid >= 0 && objs[i].uid == g_shiftDbgUid
                && t % 20 == 0)
                std::printf("dynpos: uid=%d t=%d cx=%.2f cy=%.2f on=%d\n",
                            objs[i].uid, t, cx, cy, (int)onv);

            bool rotTailed = rigTailed;

            bool rotAngleOnly = false;
            if (!rigTailed && i < rotTail.size() && !rotTail[i].empty()) {
                const DynSample& L = sm.back();
                const bool moveCarried = i < rotTailMove.size() && rotTailMove[i];
                if ((moveCarried || ((double)L.cx == cx && (double)L.cy == cy)) && t - shiftUsed > rotTailMaxT
                    && rotTailFrom(i, rotTailMaxT + shiftUsed, t, cx, cy, rotv)) {
                    rotTailed = !moveCarried;
                    rotAngleOnly = moveCarried;
                    if (rotBoxW[i] > 0.f) {
                        const double th = (double)rotv * (3.14159265358979 / 180.0);
                        const double c = std::fabs(std::cos(th)), s = std::fabs(std::sin(th));
                        hw = 0.5 * ((double)rotBoxW[i] * c + (double)rotBoxH[i] * s);
                        hh = 0.5 * ((double)rotBoxW[i] * s + (double)rotBoxH[i] * c);
                    }
                    recEndAxis(i, (double)rotv);
                }
            }

            if (!rotTailed) {
                const DynSample& L = sm.back();

                const bool resid = partsTail && cx == tailCx && cy == tailCy
                                   && (t - shiftUsed) - L.t <= kRecEndExtendTicks;
                if (((double)L.cx == cx && (double)L.cy == cy) || resid)
                    if (const int k = recEndTicks(i, t - shiftUsed)) {
                        const double rdx = resid ? tailLastDx : 0.0, rdy = resid ? tailLastDy : 0.0;
                        cx += ((double)recVx[i] - rdx) * k; cy += ((double)recVy[i] - rdy) * k;
                        if (!rotAngleOnly) {
                            hw += (double)recVhw[i] * k; hh += (double)recVhh[i] * k;
                            rotv += recVr[i] * (float)k;
                            recEndAxis(i, (double)rotv);
                        }
                    }
            }

            {
                double ax = 0.0, ay = 0.0, ahw = hw, ahh = hh, arot = std::nan("");
                if (areaPlace(i, ax, ay, &ahw, &ahh, &arot)) {
                    cx = ax;
                    cy = ay;
                    if (!std::isnan(arot)) {
                        hw = ahw;
                        hh = ahh;
                        rotv = (float)arot;
                        recEndAxis(i, arot);
                    }
                } else if (!m && i < areaAdd.size() && areaAdd[i] && !(trigRecFire[i] >= 0 && !autoClosed[i])) {

                    double adx = 0.0, ady = 0.0;
                    if (areaAddDisp(i, cx, adx, ady)) { cx += adx; cy += ady; }
                }
            }
            boxBase(i);

            bool formulaOff = formulaGoneFor(objs[i].uid) && !m && autoAnchor[i] >= 0 && !(trigRecFire[i] >= 0 && !autoClosed[i]);
            if (formulaOff) { double ax = 0.0, ay = 0.0, ahw = hw, ahh = hh, arot = std::nan(""); if (areaPlace(i, ax, ay, &ahw, &ahh, &arot)) formulaOff = false; else { cx = objs[i].cx; cy = objs[i].cy; } }
            if (g_e9cOn && !m && autoAnchor[i] >= 0 && !(trigRecFire[i] >= 0 && !autoClosed[i])) e9cMark(formulaOff ? g_e9cGoneAuto : g_e9cPlacedAuto, objs[i].uid);
            if (lastStep1) objs[i].dcx += cx - (double)objs[i].cx;
            objs[i].cx = cx; objs[i].cy = cy; objs[i].hw = hw; objs[i].hh = hh;

            if (!formulaOff && lastStep1 && i < prevCy.size())
                objs[i].dcy = (double)cy - (double)prevCy[i];

            bool offBoxHeld = false;
            if (i < offBox.size() && !offBox[i].empty()) {
                offBoxHeld = true;
                if (fireB)
                    for (const uint8_t b : offBox[i])
                        if ((mask & touchBit((int)b)) && (int)fireB[b] <= t) {
                            offBoxHeld = false;
                            break;
                        }
            }
            if (!offBoxHeld && cur[i] < sm.size() && sm[cur[i]].t <= t
                && ((i < tgMv.size() && tgMv[i]) ? recOnAtTick(sm, t) : recOnAt(sm, cur[i], t - shiftUsed)) == 0)
                onv = 0;

            {
                bool noMove = fdx == 0.f && fdy == 0.f;
                for (const AutoPart& p : autoParts[i])
                    if (p.dx != 0.f || p.dy != 0.f) { noMove = false; break; }

                if (!m && noMove
                    && (bucket[i] == PORT || bucket[i] == SPEED)
                    && cur[i] < sm.size() && sm[cur[i]].t <= t) {
                    uint8_t v = sm[cur[i]].on;

                    if (v && sm[cur[i]].t == t && cur[i] > 0
                        && !sm[cur[i] - 1].on)
                        v = 0;
                    onv = v;
                }
            }

            if (i < tailOnEv.size() && !tailOnEv[i].empty()) {
                const int after = tailOnAfter(std::max(sm.back().t, tailRecEnd), i < tgMv.size() && tgMv[i], shiftUsed);
                if (t > after)
                    onv = resolveOnAfter(sm.back().on != 0, after, tailOnEv[i].data(), tailOnEv[i].size(),
                                         mask, fireB, t) ? 1 : 0;
            }

            if (g_recTouchEnteredGiven && fireB && i < tailOnEv.size() && i < tailOnBox.size()
                && tailOnBox[i] && !tailOnEv[i].empty()) {
                int split = std::numeric_limits<int>::max();
                for (const OnEvent& e : tailOnEv[i]) {
                    if (e.box < 0 || e.box >= kTouchBits) continue;
                    const int rec = g_recOwnEntry[(size_t)e.box];
                    int st = (mask & touchBit(e.box)) ? (int)fireB[e.box] : -1;
                    if (g_touchRecEntry[(size_t)e.box] > 0) st = g_touchRecEntry[(size_t)e.box];
                    if (st == rec) continue;
                    int a = std::numeric_limits<int>::max();
                    if (st >= 0) a = std::min(a, st);
                    if (rec >= 0) a = std::min(a, rec);
                    split = std::min(split, a);
                }
                if (split != std::numeric_limits<int>::max() && t > split) {

                    const int from = split - 1;
                    size_t lo = 0, hi = sm.size();
                    while (lo + 1 < hi) {
                        const size_t md = (lo + hi) / 2;
                        if (sm[md].t <= from) lo = md; else hi = md;
                    }
                    const bool at = recOnAt(sm, lo, from) != 0;
                    onv = resolveOnAfter(at, from, tailOnEv[i].data(), tailOnEv[i].size(), mask, fireB, t) ? 1 : 0;
                    if (g_dynDbg == objs[i].uid)
                        std::printf("touchonrec t=%d uid=%d split=%d on@split=%d -> %d\n", t, objs[i].uid, split,
                                    at ? 1 : 0, (int)onv);
                }
            }

            if (i < onEv.size() && !onEv[i].empty())
                onv = resolveOn(onInit[i] != 0, onEv[i].data(), onEv[i].size(), mask, fireB, t)
                          ? 1 : 0;

            if (i < disarmEv.size() && !disarmEv[i].empty() && fireB) {
                bool any = false;
                for (const OnEvent& e : disarmEv[i])
                    if (e.autoIdx >= 0 && (size_t)e.autoIdx < g_autoTrig.size()
                        && g_autoTrig[(size_t)e.autoIdx].fireT >= 0
                        && (double)g_autoTrig[(size_t)e.autoIdx].fireT + e.delay <= (double)t
                        && (autoDisarmed(e.autoIdx, mask, fireB)

                            || (g_autoTrig[(size_t)e.autoIdx].offInit && g_autoTrig[(size_t)e.autoIdx].toggleRoot))) {
                        any = true;
                        break;
                    }

                if (any)
                    onv = (disarmInit[i] != 0
                               ? resolveOnGroups(disarmEv[i].data(), disarmEv[i].size(), mask, fireB, t)
                               : resolveOn(false, disarmEv[i].data(), disarmEv[i].size(), mask, fireB, t))
                              ? 1 : 0;
                if (any && g_dynDbg == objs[i].uid) {
                    std::printf("tapdisarm t=%d uid=%d init=%d ->%d:", t, objs[i].uid, (int)disarmInit[i], (int)onv);
                    for (const OnEvent& e : disarmEv[i]) {
                        if (e.autoIdx >= 0 && (size_t)e.autoIdx < g_autoTrig.size()) {
                            const AutoTrig& A = g_autoTrig[(size_t)e.autoIdx];
                            if (A.fireT < 0 || A.fireT > t) continue;
                            std::printf(" u%d@%d:%d%s", A.uid, A.fireT, (int)e.on,
                                        autoDisarmed(e.autoIdx, mask, fireB) ? "X" : "");
                            for (const AutoDisarm& d : g_autoDisarm[(size_t)e.autoIdx])
                                if (d.box >= 0 && d.box < kTouchBits && (mask & touchBit(d.box)))
                                    std::printf("(b%d@%d:%d)", d.box, (int)fireB[d.box], (int)d.on);
                        } else if (e.box >= 0 && (mask & touchBit(e.box)))
                            std::printf(" box%d@%d:%d", e.box, (int)fireB[e.box], (int)e.on);
                    }
                    std::printf("\n");
                }
            }

            if (i < offBox.size() && fireB)
                for (const uint8_t b : offBox[i])
                    if ((mask & touchBit((int)b)) && (int)fireB[b] <= t) { onv = 0; break; }

            if (onv && bucket[i] == NEAR && objs[i].type != 0
                && cur[i] > 0 && cur[i] < sm.size() && sm[cur[i]].on && !sm[cur[i] - 1].on) {
                if (sm[cur[i]].t == t) onNewV = 1;
                else if (sm[cur[i]].t == t - 1) onPrevV = 0;
            }

            if (onv && (bucket[i] == PORT || bucket[i] == SPEED || bucket[i] == PAD)
                && cur[i] > 0 && cur[i] < sm.size() && sm[cur[i]].on && !sm[cur[i] - 1].on && sm[cur[i]].t == t)
                onv = 0;

            if (onv && objs[i].type == 0 && cur[i] > 0 && cur[i] < sm.size() && sm[cur[i]].on && !sm[cur[i] - 1].on && sm[cur[i]].t == t)
                onv = 0;

            if (onv && bucket[i] == NEAR && objs[i].type != 0 && objs[i].hw <= 0.f && objs[i].hh <= 0.f)
                onv = 0;

            if (g_supplyOnHook && (sm.size() <= 1 || togRec(i)) && objs[i].uid >= 0) {
                int so = 0;
                if (g_supplyOnHook(objs[i].uid, so)) {
                    onv = (uint8_t)(so ? 1 : 0); onNewV = 0; onPrevV = 1;
                    if (sm.size() > 1 && onv && bucket[i] == NEAR && objs[i].type != 0 && objs[i].hw <= 0.f && objs[i].hh <= 0.f) onv = 0;
                }
            }
            objs[i].onPrev = onPrevV;
            objs[i].onNew = onNewV;
            on[i] = onv;
            objs[i].recOn = onv;
            if (objs[i].pendBox >= 0)
                objs[i].pendOff = !onv && !(mask & touchBit(objs[i].pendBox));
            if (g_geoDumpF && t >= g_geoT0 && t <= g_geoT1 && (t - g_geoT0) % g_geoStride == 0)
                std::fprintf(g_geoDumpF, "%d,%d,%.3f,%.3f,%.2f,%.2f,%d\n", t, objs[i].uid, cx, cy, hw, hh, (int)onv);
            if (g_dynDbg == objs[i].uid)
                std::printf("dyntrig t=%d uid=%d fired=%d m=%08x cx=%.3f "
                            "cy=%.3f hw=%.1f hh=%.1f on=%d\n",
                            t, objs[i].uid, (int)fired, (unsigned)m.word(0), cx, cy,
                            hw, hh, (int)onv);

            if (g_shiftStat) {
                if (shiftSaid.size() != objs.size())
                    shiftSaid.assign(objs.size(), 0);
                if (!(shiftSaid[i] & 1)) {
                    shiftSaid[i] |= 1;
                    std::printf("shiftstat: uid=%d bucket=%d t=%d\n",
                                objs[i].uid, (int)bucket[i], t);
                }
                if (shiftUsed != 0 && !(shiftSaid[i] & 2)) {
                    shiftSaid[i] |= 2;
                    std::printf("shiftnz: uid=%d bucket=%d shift=%d t=%d "
                                "anchor=%d recAnchor=%d\n",
                                objs[i].uid, (int)bucket[i], shiftUsed, t,
                                anchor, recAnchor);
                }
            }
            turnedBox(objs[i], bucket[i], (double)rotv,
                      i < everRot.size() && everRot[i] != 0,
                      i < baseOhw.size() ? (double)baseOhw[i] : 0.0, i < baseOhh.size() ? (double)baseOhh[i] : 0.0,
                      boxScale(i, bucket[i], (double)hw, (double)hh));
            carryTpY(i, cy - (double)baseCy[i]);

            if (objs[i].slope) {
                const double dy = cy - (double)baseCy[i];
                objs[i].sy0 = (double)baseSy0[i] + dy;
                objs[i].sy1 = (double)baseSy1[i] + dy;
            }
        }
        };
        const size_t nIter = idxs ? idxs->size() : objs.size();

        const size_t nWork = !idxs ? (samePure ? nNonPure : objs.size()) : (idxs == &sq.walk ? inc.nonPure.size() : nIter + (samePure ? 0 : inc.firstCut));
        forRunsN(par, nWork, nIter,
                 [&](size_t b, size_t e) { place(b, e, false); });
        if (par) place(0, nIter, true);
    }

    void forgetPlacement() { lastT = 1 << 30; incInvalidate(); }
    void saveCarry(std::vector<double>& cy) const {
        cy.resize(objs.size());
        for (size_t i = 0; i < objs.size(); ++i) cy[i] = objs[i].cy;
    }
    void loadCarry(const std::vector<double>& cy, int tPrev) {
        for (size_t i = 0; i < objs.size() && i < cy.size(); ++i) objs[i].cy = cy[i];
        lastT = tPrev;
        incInvalidate();
    }

    void resetCursors() { std::fill(cur.begin(), cur.end(), (size_t)0); incInvalidate(); }

    void seekOne(size_t i, int t, bool back, bool step1) {
        {
            const auto& sm = samples[i];
            if (sm.empty()) return;
            size_t c = back ? 0 : cur[i];
            if (back && i < smSorted.size() && smSorted[i]) {

                c = (size_t)(std::upper_bound(sm.begin() + 1, sm.end(), t, [](int v, const DynSample& r) { return v < r.t; }) - sm.begin()) - 1;
                if (g_dynSeekCheck) {
                    size_t w = 0;
                    while (w + 1 < sm.size() && sm[w + 1].t <= t) ++w;
                    ++g_dynSeekChecks;
                    if (w != c) { ++g_dynSeekDiff; c = w; }
                }
            } else
                while (c + 1 < sm.size() && sm[c + 1].t <= t) ++c;
            cur[i] = c;
            const DynSample& s = sm[c];

            if (i < prevCy.size()) {
                prevCy[i] = step1 ? objs[i].cy : (float)s.cy;
                objs[i].pcy = step1 ? prevCy[i] : __builtin_nanf("");
            }
            const float oldCx = objs[i].cx;
            objs[i].dcx =
                step1 ? ((double)s.cx - (double)oldCx)
                      : (c > 0 && sm[c].t == t && sm[c - 1].t == t - 1)
                            ? ((double)sm[c].cx - (double)sm[c - 1].cx)
                            : 0.0;
            objs[i].dcy =
                step1 ? ((double)s.cy - (double)objs[i].cy)
                      : (c > 0 && sm[c].t == t && sm[c - 1].t == t - 1)
                            ? ((double)sm[c].cy - (double)sm[c - 1].cy)
                            : 0.0;
            objs[i].cx = s.cx; objs[i].cy = s.cy;

            if (s.t < t && c + 1 < sm.size()
                && sm[c + 1].t - s.t <= kRecInterpGap
                && !recStallGap(sm, c)) {
                const DynSample& n = sm[c + 1];
                const double u = (double)(t - s.t) / (double)(n.t - s.t);
                objs[i].cx = (float)((double)s.cx + u * ((double)n.cx - (double)s.cx));
                objs[i].cy = (float)((double)s.cy + u * ((double)n.cy - (double)s.cy));
                if (step1 && i < prevCy.size())
                    objs[i].dcy = (double)objs[i].cy - (double)prevCy[i];
                if (step1) objs[i].dcx = (double)objs[i].cx - (double)oldCx;
            } else if (s.t < t && recGapLikeNeighbours(sm, c)
                       && sm[c + 1].t - s.t > kRecInterpGap) {
                const DynSample& n = sm[c + 1];
                const double u = (double)(t - s.t) / (double)(n.t - s.t);
                const auto lerp = [u](float a, float b) {
                    const double d = (double)b - (double)a;
                    return std::fabs(d) < 2.0 * kRecEps ? (float)((double)a + d * u) : a;
                };
                objs[i].cx = lerp(s.cx, n.cx);
                objs[i].cy = lerp(s.cy, n.cy);
                if (step1 && i < prevCy.size())
                    objs[i].dcy = (double)objs[i].cy - (double)prevCy[i];
                if (step1) objs[i].dcx = (double)objs[i].cx - (double)oldCx;
            }

            const bool mvExt = i < extOk.size() && extOk[i]
                               && c + 1 == sm.size() && t > s.t;
            if (mvExt) {
                const float k = (float)std::min(t - s.t, extCap[i]);
                objs[i].cx = s.cx + extVx[i] * k;
                objs[i].cy = s.cy + extVy[i] * k;
                if (step1 && i < prevCy.size())
                    objs[i].dcy = (double)objs[i].cy - (double)prevCy[i];
                if (step1) objs[i].dcx = (double)objs[i].cx - (double)oldCx;
            }
            float hwNow = s.hw, hhNow = s.hh;
            if (s.t < t && recSizeGapOk(sm, c)) {
                const DynSample& n = sm[c + 1];
                const double u = (double)(t - s.t) / (double)(n.t - s.t);
                hwNow = recSizeLerp(s.hw, n.hw, u);
                hhNow = recSizeLerp(s.hh, n.hh, u);
            }
            double rotNow = (double)s.rot;

            if (!mvExt && c + 1 == sm.size())
                if (const int k = recEndTicks(i, t)) {
                    objs[i].cx = s.cx + recVx[i] * (float)k;
                    objs[i].cy = s.cy + recVy[i] * (float)k;
                    hwNow += recVhw[i] * (float)k; hhNow += recVhh[i] * (float)k;
                    rotNow += (double)recVr[i] * k;
                    if (step1 && i < prevCy.size())
                        objs[i].dcy = (double)objs[i].cy - (double)prevCy[i];
                }
            {
                const double hhBefore = (double)objs[i].hh;
                objs[i].dhh = step1 ? ((double)hhNow - hhBefore)
                                    : (c > 0 && sm[c].t == t && sm[c - 1].t == t - 1)
                                          ? ((double)sm[c].hh - (double)sm[c - 1].hh)
                                          : 0.0;
            }
            boxBase(i);
            objs[i].hw = hwNow; objs[i].hh = hhNow;
            objs[i].onPrev = 1;
            objs[i].onNew = 0;
            on[i] = recOnAt(sm, c, t);
            if (bucket[i] == PAD && s.on && s.t == t && c > 0 && !sm[c - 1].on)
                on[i] = 0;
            if (on[i] && bucket[i] == NEAR && objs[i].type != 0 && objs[i].hw <= 0.f && objs[i].hh <= 0.f)
                on[i] = 0;

            if (bucket[i] == NEAR && objs[i].type != 0 && s.on && c > 0 && !sm[c - 1].on) {
                if (s.t == t) objs[i].onNew = 1;
                else if (s.t == t - 1) objs[i].onPrev = 0;
            }
            objs[i].recOn = (g_slopeOffLag && objs[i].slope && !s.on && s.t == t && c > 0 && sm[c - 1].on) ? 1 : s.on;
            objs[i].pendOff = 0;
            turnedBox(objs[i], bucket[i], rotNow,
                      i < everRot.size() && everRot[i] != 0,
                      i < baseOhw.size() ? (double)baseOhw[i] : 0.0, i < baseOhh.size() ? (double)baseOhh[i] : 0.0,
                      boxScale(i, bucket[i], (double)hwNow, (double)hhNow));
            obbLatch(i, t, rotNow);

            if ((objs[i].obbOk && i < everRot.size() && everRot[i]
                && i < obbBc0.size())) {
                const double a = -(rotNow - objs[i].rot) * (3.14159265358979 / 180.0);
                const double ca = std::cos(a), sa = std::sin(a);
                objs[i].bc = obbBc0[i] * ca - obbBs0[i] * sa;
                objs[i].bs = obbBc0[i] * sa + obbBs0[i] * ca;
            }
            if (objs[i].slope) {
                const double dy = (double)objs[i].cy - (double)baseCy[i];
                objs[i].sy0 = (double)baseSy0[i] + dy;
                objs[i].sy1 = (double)baseSy1[i] + dy;
            }
            carryTpY(i, (double)objs[i].cy - (double)baseCy[i]);
            if (g_dynDbg == objs[i].uid)
                std::printf("dynseek t=%d uid=%d cur=%zu/%zu cy=%.3f "
                            "(sample t=%d) at=%p\n",
                            t, objs[i].uid, c, sm.size(), (double)objs[i].cy,
                            s.t, (const void*)&objs[i]);
        }
    }

    uint32_t incSig() const {
        return (1u) | (2u) | (4u)
               | (16u) | (32u)
               | (64u) | (128u) | ((uint32_t)objs.size() << 8);
    }

    bool incOn() const {
        return g_dynDbg == -1 && g_shiftDbgUid < 0 && !g_shiftStat
               && !anyUidM1;
    }
    void incInvalidate() { inc.settled = false; inc.lastFull = false; inc.dKnown = false; inc.atT = INT_MIN; inc.pKnown = false; sq.lastT = INT_MIN; }

    static int incDurPad(double d) { return (int)std::min(std::ceil(std::max(d, 0.0)), 1.0e7) + 3; }
    bool incAnchorClass(size_t i, bool atNoop) const {
        if (atNoop || !isPure(i)) return false;
        return incAnchorBody(i);
    }

    bool sqQClass(size_t i) const {
        return (g_supplyOnHook && g_supplyOnSyncHook && !isPure(i) && isPureButSupply(i) && togRec(i) && objs[i].uid >= 0 && incAnchorBody(i, true) && trigRecFire[i] >= 0 && !autoClosed[i]);
    }
    bool k1SlotClass(size_t i) const {
        return g_supplyOnHook && g_supplyOnSyncHook && !isPure(i) && isPureButSupply(i) && i < samples.size() && (samples[i].size() == 1 || togRec(i)) && incAnchorBody(i);
    }
    bool incAnchorBody(size_t i, bool allowRecDriven = false) const {
        if (i >= autoAnchor.size() || autoAnchor[i] < 0 || (size_t)autoAnchor[i] >= g_autoTrig.size()) return false;
        if (i >= samples.size() || samples[i].empty() || i >= trigRecFire.size() || i >= autoClosed.size()
            || i >= autoDur.size() || i >= autoParts.size())
            return false;
        if (i >= recLag.size() && i >= autoLag.size()) return false;
        if (i < obbLatchT.size() && obbLatchT[i] >= 0) return false;
        if (i < rotTail.size() && !rotTail[i].empty()) return false;
        if (i < offBox.size() && !offBox[i].empty()) return false;

        if (i < tailOnEv.size())
            for (const OnEvent& e : tailOnEv[i]) {
                if (e.box >= 0) return false;
                if (e.autoIdx >= 0 && (size_t)e.autoIdx < g_autoDisarm.size() && !g_autoDisarm[(size_t)e.autoIdx].empty()) return false;
            }
        if (i < tailOnBox.size() && tailOnBox[i]) return false;
        if (i < rotSplit.size() && rotSplit[i]) return false;
        if (i < rigTail.size() && !rigTail[i].x.empty()) return false;
        if (i < extOk.size() && extOk[i]) return false;
        if (i < recOk.size() && recOk[i]) return false;
        if (objs[i].pendBox >= 0) return false;
        if (!allowRecDriven && trigRecFire[i] >= 0 && !autoClosed[i]) return false;
        for (const AutoPart& p : autoParts[i])
            if (p.trig < 0 || (size_t)p.trig >= g_autoTrig.size()) return false;
        return true;
    }
    void incAddSlot(size_t i) {
        IncState::PSlot s;
        s.obj = (uint32_t)i;
        if (inc.pSlotOf.size() <= i) inc.pSlotOf.resize(objs.size(), -1);
        inc.pSlotOf[i] = (int32_t)inc.pSlot.size();
        s.anchor = autoAnchor[i];
        const auto& sm = samples[i];
        s.rows = trigRecFire[i] >= 0 && sm.size() > 1;
        s.rowT1 = sm.size() > 1 ? sm[1].t : sm[0].t;
        s.rowTL = sm.back().t;
        s.e0 = sm[0].t - kSpanEdgeLo + g_incNarrow[0];
        s.e1 = sm[0].t + kSpanEdgeHi - g_incNarrow[1];
        if (sm.size() > 1) { s.u0 = sm[1].t - kSpanRowsLo + g_incNarrow[2]; s.u1 = sm.back().t + kSpanRowsHi - g_incNarrow[3]; }
        s.v0 = (uint32_t)inc.pUA.size();
        if (sm.size() > 1) {
            int a = 0, b = 0; bool have = false;
            const auto add = [&](int lo, int hi) {
                if (have && lo <= b + 1) b = std::max(b, hi);
                else { if (have) { inc.pUA.push_back(a); inc.pUB.push_back(b); } a = lo; b = hi; have = true; }
            };
            for (size_t k = 0; k < sm.size(); ++k) {
                int hi = sm[k].t + kSpanRowsHi;
                if (k + 1 < sm.size()) {
                    const bool vol = sm[k + 1].t - sm[k].t <= kRecInterpGap || recGapLikeNeighbours(sm, k) || recSizeGapOk(sm, k);
                    if (vol) hi = sm[k + 1].t + kSpanRowsHi;
                }
                add(sm[k].t - kSpanRowsLo, hi);
            }
            if (have) { inc.pUA.push_back(a); inc.pUB.push_back(b); }
        }
        s.v1 = (uint32_t)inc.pUA.size();
        s.p0 = (uint32_t)inc.pPartTrig.size();
        if (autoParts[i].empty()) {
            inc.pPartTrig.push_back(s.anchor);
            inc.pPartDur.push_back(incDurPad(autoDur[i]));
        } else {
            for (const AutoPart& p : autoParts[i]) {
                inc.pPartTrig.push_back(p.trig);
                inc.pPartDur.push_back(incDurPad(p.dur));
            }
        }
        s.p1 = (uint32_t)inc.pPartTrig.size();
        if (inc.pDep.size() != g_autoTrig.size()) inc.pDep.assign(g_autoTrig.size(), {});
        std::vector<int> deps{s.anchor};
        s.w0 = (uint32_t)inc.pSwTrig.size();
        if (i < tailOnEv.size() && !tailOnEv[i].empty()) {
            inc.pSwTrig.push_back(-1);
            inc.pSwAt.push_back((double)std::max(sm.back().t, tailRecEnd) + 1.0);
            for (const OnEvent& e : tailOnEv[i]) {
                const double lag = offAfterLag(e);
                if (e.autoIdx >= 0) {
                    if ((size_t)e.autoIdx >= g_autoTrig.size()) continue;
                    inc.pSwTrig.push_back(e.autoIdx);
                    inc.pSwAt.push_back(e.delay + lag);
                    deps.push_back(e.autoIdx);
                } else if (e.at >= 0) {
                    inc.pSwTrig.push_back(-1);
                    inc.pSwAt.push_back(std::ceil((double)e.at + e.delay + lag));
                }
            }
        }
        s.w1 = (uint32_t)inc.pSwTrig.size();
        for (uint32_t q = s.p0; q < s.p1; ++q) {
            const int b = inc.pPartTrig[q];
            deps.push_back(b);
            if ((size_t)b < g_autoStopBy.size())
                for (const int st : g_autoStopBy[(size_t)b]) deps.push_back(st);
        }
        std::sort(deps.begin(), deps.end());
        deps.erase(std::unique(deps.begin(), deps.end()), deps.end());
        for (const int b : deps)
            if (b >= 0 && (size_t)b < inc.pDep.size()) inc.pDep[(size_t)b].push_back((uint32_t)inc.pSlot.size());
        inc.pSlot.push_back(s);
    }

    void incPRecompute(IncState::PSlot& s) const {
        int lo = INT_MAX, hi = INT_MIN;
        const int F = g_autoTrig[(size_t)s.anchor].fireT;
        if (F >= 0) {
            lo = F - kSpanDateLo;
            hi = F + kSpanRowsHi;
            if (s.rows) {
                const size_t o = s.obj;
                int recAnchor = trigRecFire[o] - (o < autoLag.size() ? autoLag[o] : recLag[o]);
                if (o < anchorUnrec.size() && anchorUnrec[o]) recAnchor = F;
                else if (o < recAnchorX.size() && recAnchorX[o] >= 0) recAnchor = recAnchorX[o];
                const int shift = F - recAnchor;
                lo = std::min(lo, s.rowT1 + shift - kSpanRowsLo);
                hi = std::max(hi, s.rowTL + shift + kSpanRowsHi);
            }
        }
        for (uint32_t q = s.p0; q < s.p1; ++q) {
            const int f = g_autoTrig[(size_t)inc.pPartTrig[q]].fireT;
            if (f < 0) continue;
            lo = std::min(lo, f - kSpanDateLo);
            hi = std::max(hi, f + inc.pPartDur[q]);
        }
        s.d0 = lo == INT_MAX ? lo : lo + g_incNarrow[4];
        s.d1 = hi == INT_MIN ? hi : hi - g_incNarrow[5];
    }

    void incPSyncAll() {
        if (inc.pSlot.empty()) return;
        ++pSlotMut;
        inc.pFire.resize(g_autoTrig.size());
        for (size_t b = 0; b < g_autoTrig.size(); ++b) inc.pFire[b] = g_autoTrig[b].fireT;
        for (IncState::PSlot& s : inc.pSlot) { incPRecompute(s); s.force = INT_MIN; }
        inc.pKnown = true;
    }

    size_t incPWake(int t) {
        inc.pWoke.clear();
        if (inc.pSlot.empty()) return 0;
        ++g_incStats.pWakes;
        if (!inc.pKnown || inc.pFire.size() != g_autoTrig.size() || inc.pDep.size() != g_autoTrig.size()) {
            incPSyncAll();
            ++pSlotMut;
            for (IncState::PSlot& s : inc.pSlot) { s.force = t + 1; inc.pWoke.push_back(s.obj); }
            g_incStats.pWokeObjs += (long long)inc.pWoke.size();
            return inc.pWoke.size();
        }
        std::vector<uint32_t> slots;
        for (size_t b = 0; b < g_autoTrig.size(); ++b) {
            if (g_autoTrig[b].fireT == inc.pFire[b]) continue;
            inc.pFire[b] = g_autoTrig[b].fireT;
            for (const uint32_t q : inc.pDep[b]) slots.push_back(q);
        }
        if (slots.empty()) return 0;
        ++pSlotMut;
        std::sort(slots.begin(), slots.end());
        slots.erase(std::unique(slots.begin(), slots.end()), slots.end());
        for (const uint32_t q : slots) {
            IncState::PSlot& s = inc.pSlot[q];
            incPRecompute(s);
            s.force = t + 1;
            inc.pWoke.push_back(s.obj);
        }
        g_incStats.pWokeObjs += (long long)inc.pWoke.size();
        return inc.pWoke.size();
    }

    int incPSwTick(uint32_t q) const {
        const int b = inc.pSwTrig[q];
        if (b < 0) return (int)inc.pSwAt[q];
        const int f = g_autoTrig[(size_t)b].fireT;
        return f < 0 ? INT_MIN : (int)std::ceil((double)f + inc.pSwAt[q]);
    }

    static constexpr int kPSwLo = 0, kPSwHi = 1;

    bool incPUseEv(const IncState::PSlot& s) const { return (s.v1 > s.v0 && s.d0 == INT_MAX); }

    int incPUFind(const IncState::PSlot& s, int t) const {
        const auto b = inc.pUB.begin() + s.v0, e = inc.pUB.begin() + s.v1;
        const auto it = std::lower_bound(b, e, t);
        return it == e ? -1 : (int)(it - inc.pUB.begin());
    }
    bool incPUActive(const IncState::PSlot& s, int t) const {
        if (!incPUseEv(s)) return t >= s.u0 && t <= s.u1;
        const int q = incPUFind(s, t);
        return q >= 0 && t >= inc.pUA[(size_t)q];
    }
    bool incPActive(const IncState::PSlot& s, int t) const {
        if (s.force >= t || (t >= s.e0 && t <= s.e1) || incPUActive(s, t) || (t >= s.d0 && t <= s.d1)) return true;
        return incPSwActive(s, t);
    }
    bool incPSwActive(const IncState::PSlot& s, int t) const {
        for (uint32_t q = s.w0; q < s.w1; ++q) {
            const int c = incPSwTick(q);
            if (c != INT_MIN && (long long)t >= (long long)c - kPSwLo && (long long)t <= (long long)c + kPSwHi) return true;
        }
        return false;
    }
    static constexpr int kIncBuildAfter = 32;
    void incBuild() {
        ++g_incStats.builds;
        ++incBuilds;
        const auto tb0 = std::chrono::steady_clock::now();
        inc = IncState();
        const size_t n = objs.size();
        inc.gen = g_dynPlaceGen;
        inc.sig = incSig();
        constexpr int kMaxExt = 4096;
        constexpr int kMaxGap = 4096;
        constexpr int64_t kMaxSpan = 1 << 24;
        std::vector<std::pair<int, uint32_t>> ev;
        std::vector<std::pair<int, double>> dEvs;
        int lo = INT_MAX, hi = INT_MIN;
        for (size_t i = 0; i < n; ++i) {
            const bool pure = isPure(i);
            const bool atNoop = pure && i < autoAnchor.size() && autoAnchor[i] < 0;
            if (!pure) inc.nonPure.push_back((uint32_t)i);
            if (!atNoop) inc.atList.push_back((uint32_t)i);
            if (i >= samples.size() || samples[i].empty()) continue;
            const auto& sm = samples[i];

            bool isC = false, isD = false;
            if (!atNoop && pure && i < autoAnchor.size() && autoAnchor[i] >= 0 && i < trigRecFire.size()
                && trigRecFire[i] < 0 && i < autoDx.size() && i < autoDy.size() && autoDx[i] == 0.f
                && autoDy[i] == 0.f && i < autoParts.size() && (i >= rotTail.size() || rotTail[i].empty())
                && (i >= offBox.size() || offBox[i].empty()) && objs[i].pendBox < 0) {
                isC = true;
                for (const AutoPart& p : autoParts[i])
                    if (p.dx != 0.f || p.dy != 0.f) { isC = false; break; }

                if (isC && i < tailOnEv.size() && !tailOnEv[i].empty()) {
                    isD = true;
                    for (const OnEvent& e : tailOnEv[i])
                        if (e.box >= 0) { isC = isD = false; break; }
                }
            }
            bool alwaysI = (!atNoop && !isC) || (i < obbLatchT.size() && obbLatchT[i] >= 0);
            const size_t evBegin = ev.size();
            if (alwaysI && (incAnchorClass(i, atNoop) || k1SlotClass(i))) {
                incAddSlot(i);
                continue;
            }
            if (!alwaysI) {
                const size_t m = sm.size();
                for (size_t k = 0; k < m && !alwaysI; ++k) {
                    const int Tk = sm[k].t;
                    ev.push_back({Tk, (uint32_t)i});
                    ev.push_back({Tk + 1, (uint32_t)i});
                    if (k + 1 < m) {
                        const int gap = sm[k + 1].t - Tk;

                        const bool vol = gap <= kRecInterpGap || recGapLikeNeighbours(sm, k)
                                         || recSizeGapOk(sm, k);
                        if (vol && gap > 2) {
                            if (gap > kMaxGap) { alwaysI = true; break; }
                            for (int v = Tk + 2; v < sm[k + 1].t; ++v) ev.push_back({v, (uint32_t)i});
                        }
                    } else {
                        int ext = 0;
                        if (i < extOk.size() && extOk[i])
                            ext = std::max(ext, extCap[i]);
                        if (i < recOk.size() && recOk[i]) ext = std::max(ext, kRecEndExtendTicks);
                        if (ext > kMaxExt) { alwaysI = true; break; }
                        for (int v = Tk + 2; v <= Tk + ext + 1; ++v) ev.push_back({v, (uint32_t)i});
                    }
                }
                if (!alwaysI && isD) {

                    const int after = std::max(sm.back().t, tailRecEnd);
                    ev.push_back({after + 1, (uint32_t)i});
                    ev.push_back({after + 2, (uint32_t)i});
                    for (const OnEvent& e : tailOnEv[i]) {
                        const double lag = offAfterLag(e);
                        if (e.autoIdx >= 0) {
                            if ((size_t)e.autoIdx < g_autoTrig.size()) dEvs.push_back({e.autoIdx, e.delay + lag});
                        } else if (e.at >= 0) {
                            const int c = (int)std::ceil((double)e.at + e.delay + lag);
                            ev.push_back({c, (uint32_t)i});
                            ev.push_back({c + 1, (uint32_t)i});
                        }
                    }
                }
            }
            if (alwaysI) {
                ev.resize(evBegin);
                inc.always.push_back((uint32_t)i);
            } else {
                if (isD) inc.dList.push_back((uint32_t)i);
                for (size_t q = evBegin; q < ev.size(); ++q) {
                    lo = std::min(lo, ev[q].first);
                    hi = std::max(hi, ev[q].first);
                }
            }
        }
        std::sort(dEvs.begin(), dEvs.end());
        dEvs.erase(std::unique(dEvs.begin(), dEvs.end()), dEvs.end());
        inc.dEv = dEvs;
        for (const auto& d : dEvs)
            if (inc.dTrigs.empty() || inc.dTrigs.back() != d.first) inc.dTrigs.push_back(d.first);
        if (!ev.empty()) {
            if ((int64_t)hi - (int64_t)lo > kMaxSpan) { ++g_incStats.buildFail; inc.failed = true; return; }
            std::sort(ev.begin(), ev.end());
            ev.erase(std::unique(ev.begin(), ev.end()), ev.end());
            inc.evT0 = lo;
            inc.evT1 = hi;
            inc.evStart.assign((size_t)(hi - lo) + 2, 0);
            for (const auto& e : ev) ++inc.evStart[(size_t)(e.first - lo) + 1];
            for (size_t q = 1; q < inc.evStart.size(); ++q) inc.evStart[q] += inc.evStart[q - 1];
            inc.evObj.reserve(ev.size());
            for (const auto& e : ev) inc.evObj.push_back(e.second);
        }
        inc.valid = true;
        inc.wUntil.clear(); inc.wList.clear(); inc.wSorted = true;
        { long long n = 0; for (const IncState::PSlot& s : inc.pSlot) n += s.w1 > s.w0; g_incStats.pSwSlots = n; }
        if (g_phaseProf) {
            size_t nonPure = 0, rec = 0, noRec = 0, closed = 0, p0 = 0, p1 = 0, p2 = 0, tails = 0, ext = 0, rt = 0, off = 0,
                   latch = 0, tailOn = 0, split = 0, nrow1 = 0, simple = 0;
            for (const uint32_t u : inc.always) {
                if (!isPure(u)) { ++nonPure; continue; }
                const bool hasRec = u < trigRecFire.size() && trigRecFire[u] >= 0 && u < samples.size() && samples[u].size() > 1;
                (hasRec ? rec : noRec)++;
                const bool cl = u < autoClosed.size() && autoClosed[u];
                closed += cl;
                const size_t np = u < autoParts.size() ? autoParts[u].size() : 0;
                (np == 0 ? p0 : np == 1 ? p1 : p2)++;
                const bool rtl = u < rotTail.size() && !rotTail[u].empty();
                const bool ofb = u < offBox.size() && !offBox[u].empty();
                const bool lat = u < obbLatchT.size() && obbLatchT[u] >= 0;
                const bool ton = u < tailOnEv.size() && !tailOnEv[u].empty();
                const bool spl = u < rotSplit.size() && rotSplit[u];
                const bool ex = (u < extOk.size() && extOk[u]) || (u < recOk.size() && recOk[u]);
                rt += rtl; off += ofb; latch += lat; tailOn += ton; split += spl; ext += ex;
                tails += (u < rigTail.size() && !rigTail[u].x.empty());
                if (u < samples.size() && samples[u].size() <= 1) ++nrow1;
                if (hasRec && !cl && !rtl && !ofb && !lat && !ton && !spl && !(u < rigTail.size() && !rigTail[u].x.empty())) ++simple;
            }
            std::printf("incbuild: always=%zu: non-pure %zu | pure: with recording %zu (simple %zu), without %zu; closed %zu; autoParts 0/1/2+ = %zu/%zu/%zu; "
                        "rotTail %zu offBox %zu latch %zu tailOn %zu split %zu rigTail %zu ext %zu 1-row %zu\n",
                        inc.always.size(), nonPure, rec, simple, noRec, closed, p0, p1, p2, rt, off, latch, tailOn, split, tails, ext, nrow1);
        }
        g_incStats.buildMs +=std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tb0).count();
        if (g_phaseProf)
            std::printf("incbuild: %zu objects: %zu non-pure, %zu in applyTriggers' first walk, %zu placed on every tick, "
                        "%zu d-class (%zu switches on %zu triggers), %zu row events\n",
                        n, inc.nonPure.size(), inc.atList.size(), inc.always.size(), inc.dList.size(), inc.dEv.size(),
                        inc.dTrigs.size(), inc.evObj.size());
    }

    std::vector<float> cenCx, cenCy, cenMaxX;
    std::vector<uint8_t> cenOn, cenCatch;
    int cenT = INT_MIN;
    void censusAlways(int t, double wLo, double wHi) {
        if (!inc.valid || cenT == t) return;
        const bool shadowOk = cenT == t - 1 && cenCx.size() == objs.size();
        if (cenCx.size() != objs.size()) {
            cenCx.assign(objs.size(), 0.f); cenCy.assign(objs.size(), 0.f); cenOn.assign(objs.size(), 0);
            cenMaxX.assign(objs.size(), 0.f); cenCatch.assign(objs.size(), 0);
            for (size_t i = 0; i < objs.size(); ++i) {
                float mx = objs[i].cx;
                if (i < samples.size()) for (const DynSample& s : samples[i]) mx = std::max(mx, s.cx);
                bool catches = !isPure(i) || (i < rotTail.size() && !rotTail[i].empty());
                if (i < autoParts.size())
                    for (const AutoPart& p : autoParts[i]) {
                        mx += std::max(0.f, p.dx);
                        if (p.mover != 0 || p.tmode != 0) catches = true;
                    }
                cenMaxX[i] = mx;
                cenCatch[i] = catches ? 1 : 0;
            }
        }
        cenT = t;
        CenStats& c = g_cen;
        for (const uint32_t u : inc.always) {
            const Obj& o = objs[u];
            const bool moved = shadowOk && (o.cx != cenCx[u] || o.cy != cenCy[u] || on[u] != cenOn[u]);
            const int zone = (o.cx + o.hw >= wLo - 60 && o.cx - o.hw <= wHi + 60) ? 0 : (o.cx - o.hw > wHi + 60) ? 1 : 2;
            if (shadowOk) {
                ++c.n; ++c.zone[zone][moved ? 1 : 0];
                if (zone == 2 && !cenCatch[u] && (double)cenMaxX[u] + o.hw + 60 < wLo - 60) ++c.never[moved ? 1 : 0];
                if (zone == 2 && cenCatch[u]) ++c.behindCatch[moved ? 1 : 0];
                if (!moved) {
                    const int aa = u < autoAnchor.size() ? autoAnchor[u] : -1;
                    if (aa >= 0 && (size_t)aa < g_autoTrig.size() && g_autoTrig[(size_t)aa].fireT >= 0) ++c.idleFired;
                    else ++c.idleUnfired;
                }
            }
            cenCx[u] = o.cx; cenCy[u] = o.cy; cenOn[u] = on[u];
        }
        if (shadowOk) ++c.ticks;
    }

    void incNotedPlaced(int t) {
        inc.dFire.resize(inc.dTrigs.size());
        for (size_t q = 0; q < inc.dTrigs.size(); ++q) inc.dFire[q] = g_autoTrig[(size_t)inc.dTrigs[q]].fireT;
        int nx = INT_MAX;
        for (const auto& d : inc.dEv) {
            const int ft = g_autoTrig[(size_t)d.first].fireT;
            if (ft < 0) continue;
            const double c = std::ceil((double)ft + d.second);
            if (c > (double)t && c < (double)nx) nx = (int)c;
        }
        inc.dNext = nx;
        inc.dKnown = true;
        inc.atT = t;
    }

    const std::vector<uint32_t>* incAtFirstList(int t) { return incWithWrote(incAtFirstList1(t), t, inc.wBufF); }
    const std::vector<uint32_t>* incAtFirstList1(int t) {
        const bool incTick = inc.procT == t && (inc.atT == t || inc.atT == t - 1) && inc.dKnown;
        inc.firstCut = 0;
        if (!incTick) { incNotedPlaced(t); incPSyncAll(); return &inc.atList; }
        const std::vector<uint32_t>* l = sqWithTodoA(incAtFirstList0(t));
        if (!inc.procShort) return l;

        static const bool qchk = std::getenv("QLISTCHECK") != nullptr;
        if (sqShortOk()) {
            sqTodoAlways(sq.tNow);
            inc.firstCut = inc.procCut;
            if (sq.tNow != inc.procTodo) {
                inc.procF.clear();
                std::set_union(l->begin(), l->end(), sq.tNow.begin(), sq.tNow.end(), std::back_inserter(inc.procF));
                l = &inc.procF;
            }
            if (qchk) sqListCheck(*l, "applyTriggers", t);
            return l;
        }
        inc.procF.clear();
        std::set_union(l->begin(), l->end(), inc.always.begin(), inc.always.end(), std::back_inserter(inc.procF));
        return &inc.procF;
    }
    const std::vector<uint32_t>* incAtFirstList0(int t) {
        inc.atT = t;

        const size_t pw = incPWake(t);
        bool wake = false;
        if (!inc.dList.empty()) {
            wake = t >= inc.dNext;
            for (size_t q = 0; !wake && q < inc.dTrigs.size(); ++q)
                wake = g_autoTrig[(size_t)inc.dTrigs[q]].fireT != inc.dFire[q];
        }
        if (!wake && pw == 0) return &inc.proc;
        if (wake) incNotedPlaced(t);
        std::vector<uint32_t> extra;
        if (wake && pw > 0)
            std::set_union(inc.dList.begin(), inc.dList.end(), inc.pWoke.begin(), inc.pWoke.end(), std::back_inserter(extra));
        else if (wake)
            extra = inc.dList;
        else
            extra = inc.pWoke;
        inc.procD.clear();
        std::set_union(inc.proc.begin(), inc.proc.end(), extra.begin(), extra.end(), std::back_inserter(inc.procD));
        return &inc.procD;
    }

    std::vector<uint8_t> smSorted;
    void seekSortedPrep() {
        if (smSorted.size() == samples.size()) return;
        smSorted.assign(samples.size(), 1);
        for (size_t i = 0; i < samples.size(); ++i)
            for (size_t k = 1; k < samples[i].size(); ++k)
                if (samples[i][k].t < samples[i][k - 1].t) { smSorted[i] = 0; break; }
    }
    void seekFull(int t, bool back, bool step1, bool par) {
        ++g_incStats.seekFull;
        if (back) seekSortedPrep();
        forRuns(par, objs.size(), [&](size_t b, size_t e) {
            for (size_t i = b; i < e; ++i) { if (sq.active && sq.skip[i]) continue; seekOne(i, t, back, step1); }
        });
        if (back && g_dynSeekCheck)
            std::printf("dynseek check: %lld backward seeks searched and walked, %lld differ\n", g_dynSeekChecks.load(), g_dynSeekDiff.load());
    }

    const std::vector<uint32_t>* sqWithTodoA(const std::vector<uint32_t>* l) {
        if (!sq.active || sq.todoA.empty()) return l;
        inc.procE.clear();
        std::set_union(l->begin(), l->end(), sq.todoA.begin(), sq.todoA.end(), std::back_inserter(inc.procE));
        return &inc.procE;
    }

    void incProcList(int t) {
        SqTimer tmP(g_sqStats.nsProc, g_phaseProf);
        incProcList0(t);
        if (sq.active && !sq.todoA.empty()) {
            std::vector<uint32_t>& p = inc.proc;
            std::vector<uint32_t> merged;
            merged.reserve(p.size() + sq.todoA.size());
            std::set_union(p.begin(), p.end(), sq.todoA.begin(), sq.todoA.end(), std::back_inserter(merged));
            p.swap(merged);
        }
        if (inc.procShort) {
            sqTodoAlways(inc.procTodo);
            if (!inc.procTodo.empty()) {
                std::vector<uint32_t>& p = inc.proc;
                std::vector<uint32_t> merged;
                merged.reserve(p.size() + inc.procTodo.size());
                std::set_union(p.begin(), p.end(), inc.procTodo.begin(), inc.procTodo.end(), std::back_inserter(merged));
                p.swap(merged);
            }
            static const bool qchk = std::getenv("QLISTCHECK") != nullptr;
            if (qchk) sqListCheck(inc.proc, "seek", t);
        }
        if (incWithWrote(&inc.proc, t, inc.wBuf) != &inc.proc) inc.proc.swap(inc.wBuf);
    }
    void incProcList0(int t) {
        std::vector<uint32_t>& p = inc.proc;
        p.clear();
        inc.procShort = sqShortOk();
        const std::vector<uint32_t>& alw = inc.procShort ? sq.alwHard : inc.always;
        inc.procCut = inc.procShort ? inc.always.size() - sq.alwHard.size() : 0;
        if (t < inc.evT0 || t > inc.evT1 || inc.evStart.empty()) {
            p = alw;
        } else {
            const uint32_t* a = inc.evObj.data() + inc.evStart[(size_t)(t - inc.evT0)];
            const uint32_t* ae = inc.evObj.data() + inc.evStart[(size_t)(t - inc.evT0) + 1];
            std::merge(alw.begin(), alw.end(), a, ae, std::back_inserter(p));
        }
        if (inc.pSlot.empty()) return;

        incPWake(t);
        std::vector<uint32_t>& selOwn = inc.procD;
        const bool shared = sq.active && sq.selOk && sq.selT == t;
        if (!shared || sq.check) {
            selOwn.clear();
            for (const IncState::PSlot& s : inc.pSlot)
                if (incPActive(s, t)) { selOwn.push_back(s.obj); if (!shared && s.w1 > s.w0 && g_phaseProf && incPSwActive(s, t)) ++g_incStats.pSwListed; }
            if (shared) g_sqStats.selChecked.fetch_add(1, std::memory_order_relaxed);
            if (shared && selOwn != sq.sel) {
                std::printf("k1check: the slots' list sqGateAnchored made for t=%d (%zu) is not the one the seek makes (%zu)\n", t, sq.sel.size(), selOwn.size());
                std::fflush(stdout);
                std::abort();
            }
        }
        const std::vector<uint32_t>& sel = shared ? sq.sel : selOwn;
        ++g_incStats.pTicks;
        g_incStats.pPlaced += (long long)sel.size();
        g_incStats.pSlots += (long long)inc.pSlot.size();
        std::vector<uint32_t> merged;
        merged.reserve(p.size() + sel.size());
        std::merge(p.begin(), p.end(), sel.begin(), sel.end(), std::back_inserter(merged));
        p.swap(merged);
    }
    void seekInc(int t, bool par) {
        incProcList(t);
        inc.procT = t;
        const std::vector<uint32_t>& p = inc.proc;
        ++g_incStats.seekInc;
        g_incStats.procInc += (long long)p.size();
        g_incStats.objsInc += (long long)objs.size();
        forRunsN(par, p.size() + inc.procCut, p.size(), [&](size_t b, size_t e) {
            for (size_t k = b; k < e; ++k) { if (sq.active && sq.skip[p[k]]) continue; seekOne(p[k], t, false, true); }
        });
        inc.lastFull = false;
    }

    struct IncSnap {
        std::vector<unsigned char> objs;
        std::vector<float> prevCy;
        std::vector<uint8_t> on;
        std::vector<size_t> cur;
        std::vector<double> lockX;
        uint64_t pureEpoch = 0;
        int pureT = 0;
        std::vector<int> pureFire;
    };
    static_assert(std::is_trivially_copyable<Obj>::value, "incplacecheck copies objs bytes");
    void incTake(IncSnap& s) const {
        s.objs.resize(objs.size() * sizeof(Obj));
        if (!objs.empty()) std::memcpy(s.objs.data(), objs.data(), s.objs.size());
        s.prevCy = prevCy; s.on = on; s.cur = cur;
        s.lockX.resize(g_autoTrig.size());
        for (size_t k = 0; k < g_autoTrig.size(); ++k) { const AutoTrig& a = g_autoTrig[k]; s.lockX[k] = a.lockLastX; }
        s.pureEpoch = pureEpoch; s.pureT = pureT; s.pureFire = pureFire;
    }
    void incPut(const IncSnap& s) {
        if (!objs.empty()) std::memcpy(objs.data(), s.objs.data(), s.objs.size());
        prevCy = s.prevCy; on = s.on; cur = s.cur;
        for (size_t k = 0; k < g_autoTrig.size() && k < s.lockX.size(); ++k) { AutoTrig& a = g_autoTrig[k]; a.lockLastX = s.lockX[k]; }
        pureEpoch = s.pureEpoch; pureT = s.pureT; pureFire = s.pureFire;
    }

    size_t incDiff(const IncSnap& a, const IncSnap& b, const char* what, int t) const {
        size_t bad = 0;
        const size_t S = sizeof(Obj);
        for (size_t i = 0; i < objs.size(); ++i) {
            bool objSame = std::memcmp(&a.objs[i * S], &b.objs[i * S], S) == 0;
            if (!objSame && gpPending && lastStep1 && i < gpCx.size() && !isPure(i)) {
                Obj xa, xb;
                std::memcpy(&xa, &a.objs[i * S], S);
                std::memcpy(&xb, &b.objs[i * S], S);
                xb.dcx = xa.dcx; xb.dcy = xa.dcy; xb.pcy = xa.pcy;
                objSame = std::memcmp(&xa, &xb, S) == 0;
                if (objSame) ++g_incStats.gpStep;
            }
            const bool same = objSame
                              && (i >= a.prevCy.size() || a.prevCy[i] == b.prevCy[i] || (a.prevCy[i] != a.prevCy[i] && b.prevCy[i] != b.prevCy[i]))
                              && (i >= a.on.size() || a.on[i] == b.on[i]);
            if (same) continue;
            if (++bad <= 5) {
                Obj oa, ob;
                std::memcpy(&oa, &a.objs[i * S], S);
                std::memcpy(&ob, &b.objs[i * S], S);
                size_t byteAt = 0;
                for (size_t q = 0; q < S; ++q)
                    if (a.objs[i * S + q] != b.objs[i * S + q]) { byteAt = q; break; }
                std::printf("incplacecheck: MISMATCH %s t=%d obj=%zu uid=%d byte=%zu inc(cx %.4f cy %.4f hw %.4f hh %.4f dcy %.4f "
                            "prevCy %.4f on %d) plain(cx %.4f cy %.4f hw %.4f hh %.4f dcy %.4f prevCy %.4f on %d)\n",
                            what, t, i, oa.uid, byteAt, oa.cx, oa.cy, oa.hw, oa.hh, oa.dcy,
                            i < a.prevCy.size() ? (double)a.prevCy[i] : 0.0, i < a.on.size() ? (int)a.on[i] : -1,
                            ob.cx, ob.cy, ob.hw, ob.hh, ob.dcy, i < b.prevCy.size() ? (double)b.prevCy[i] : 0.0,
                            i < b.on.size() ? (int)b.on[i] : -1);
            }
        }
        return bad;
    }

    IncSnap chkPre;
    int chkT = INT_MIN;
    void seekChecked(int t, bool par) {
        if (anyTrig || anyAuto) {
            incTake(chkPre);
            chkT = t;
            seekInc(t, par);
            return;
        }
        IncSnap pre, a, b;
        incTake(pre);
        seekInc(t, par);
        incTake(a);
        incPut(pre);
        seekFull(t, false, true, par);
        incTake(b);
        ++g_incStats.checked;
        g_incStats.mismatch += (long long)incDiff(a, b, "seek", t);
        inc.lastFull = false;
    }

    void seek(int t, bool atFollows = false) {
        if (objs.empty() || t == lastT) return;
        if (extOk.size() != objs.size()) prepareExtend();
        if (recOk.size() != objs.size()) prepareRecEnd();

        ++seekEpoch;
        if (byBucketN != objs.size()) rebuildBuckets();
        const bool back = (t < lastT);

        const bool step1 = !back && (t == lastT + 1);
        lastStep1 = step1;
        lastT = t;

        if (obbBc0.size() != objs.size()) {
            obbBc0.resize(objs.size()); obbBs0.resize(objs.size());
            for (size_t i = 0; i < objs.size(); ++i) { obbBc0[i] = objs[i].bc; obbBs0[i] = objs[i].bs; }
        }

        const bool par = g_dynDbg == -1 && !anyUidM1;
        inc.procT = INT_MIN;
        if (!incOn()) {
            inc.valid = false;
            incInvalidate();
            seekFull(t, back, step1, par);
            return;
        }
        if (!atFollows) {
            incInvalidate();
            seekFull(t, back, step1, par);
            return;
        }
        if (inc.gen != g_dynPlaceGen || inc.sig != incSig()) {
            inc = IncState();
            inc.gen = g_dynPlaceGen;
            inc.sig = incSig();
        }
        if (!inc.valid) {

            inc.runLen = step1 ? inc.runLen + 1 : 0;
            if (inc.runLen < kIncBuildAfter || inc.failed) {
                seekFull(t, back, step1, par);
                return;
            }
            incBuild();
            incInvalidate();
        }
        if (inc.valid && inc.settled && step1) {
            if (g_incCheck) seekChecked(t, par); else seekInc(t, par);
            return;
        }
        seekFull(t, back, step1, par);

        inc.settled = inc.valid && step1 && inc.lastFull;
        inc.lastFull = true;
    }

    void boxBase(size_t i) {
        if (i >= baseHw.size() || baseHw[i] >= 0.f) return;
        baseHw[i] = objs[i].hw; baseHh[i] = objs[i].hh; baseOhw[i] = (float)objs[i].ohw; baseOhh[i] = (float)objs[i].ohh;
    }
    double boxScale(size_t i, uint8_t bucketOf, double hwNow, double hhNow) const {
        if ((bucketOf != PORT && bucketOf != SPEED) || i >= baseHw.size() || baseHw[i] <= 0.5f || baseHh[i] <= 0.5f) return 1.0;
        const double kw = hwNow / (double)baseHw[i], kh = hhNow / (double)baseHh[i];
        return (kw > 0.05 && std::fabs(kw - kh) <= 0.01) ? kw : 1.0;
    }    static void turnedBox(Obj& o, uint8_t bucketOf, double rotDeg,
                          bool everRot = false, double ohw0 = 0.0, double ohh0 = 0.0, double kScale = 1.0) {
        if (bucketOf == ORB) {
            o.rotTurned = everRot ? 1 : 0;
            if ((o.type == 37 || o.type == 38)) o.rot = rotDeg;

            if (std::fabs(o.hw - o.hh) > 0.01) return;
            const double om = std::fabs(std::fmod(rotDeg, 90.0));
            if (om <= 0.5 || om >= 89.5) {
                o.oriented = 0;
                return;
            }
            const double th = rotDeg * 3.14159265358979 / 180.0;
            const double k = std::fabs(std::cos(th)) + std::fabs(std::sin(th));
            o.rot = rotDeg;
            o.oriented = 1;
            o.ohw = o.ohh = o.hw / k;
            o.rc = std::cos(-th); o.rs = std::sin(-th);
            return;
        }
        if (bucketOf == PAD) {

            if (o.oriented) {
                o.rot = rotDeg;
                const double thp = rotDeg * 3.14159265358979 / 180.0;
                o.rc = std::cos(-thp); o.rs = std::sin(-thp);
                return;
            }
            const double omp = std::fabs(std::fmod(rotDeg, 90.0));
            if (omp <= 0.01 || omp >= 89.99) return;
            const double thp = rotDeg * 3.14159265358979 / 180.0;
            const double cp = std::fabs(std::cos(thp)), sp = std::fabs(std::sin(thp));
            const double detp = cp * cp - sp * sp;
            if (std::fabs(detp) < 0.1) return;
            const double Wp = ((double)o.hw * cp - (double)o.hh * sp) / detp;
            const double Hp = ((double)o.hh * cp - (double)o.hw * sp) / detp;
            if (Wp <= 0.5 || Hp <= 0.5) return;
            o.rot = rotDeg;
            o.oriented = 1;
            o.ohw = Wp; o.ohh = Hp;
            o.rc = std::cos(-thp); o.rs = std::sin(-thp);
            return;
        }

        if (bucketOf == NEAR && o.type == 2 && o.oriented && o.radius <= 0.0 && everRot && gdev::g_objrectsStartScale) {
            const double th = rotDeg * 3.14159265358979 / 180.0;
            o.rot = rotDeg;
            o.rc = std::cos(-th); o.rs = std::sin(-th);
            return;
        }
        if (bucketOf != PORT && bucketOf != SPEED) return;
        o.rot = rotDeg;

        if (o.oriented) {
            if (ohw0 > 0.0 && ohh0 > 0.0) { o.ohw = ohw0 * kScale; o.ohh = ohh0 * kScale; }
            const double th2 = rotDeg * 3.14159265358979 / 180.0;

            if (g_portalObbInv && kScale == 1.0 && ohw0 > 0.0 && ohh0 > 0.0) {
                const double ci = std::fabs(std::cos(th2)), si = std::fabs(std::sin(th2)), det = ci * ci - si * si;
                if (std::fabs(det) >= 0.1) {
                    const double Wi = ((double)o.hw * ci - (double)o.hh * si) / det, Hi = ((double)o.hh * ci - (double)o.hw * si) / det;
                    if (Wi > 0.5 && Hi > 0.5) { o.ohw = Wi; o.ohh = Hi; o.hasGc = 0; }
                }
            }
            o.rc = std::cos(-th2); o.rs = std::sin(-th2);
            return;
        }
        const double om = std::fabs(std::fmod(rotDeg, 90.0));

        if (om <= 0.5 && everRot && o.hw > 0.5 && o.hh > 0.5) {
            o.oriented = 1;
            o.ohw = o.hw; o.ohh = o.hh;

            if (((long long)std::llround(rotDeg / 90.0)) & 1)
                std::swap(o.ohw, o.ohh);
            const double th0 = rotDeg * 3.14159265358979 / 180.0;
            o.rc = std::cos(-th0); o.rs = std::sin(-th0);
            return;
        }
        if (om <= 0.5 || om >= 89.5) return;
        const double th = rotDeg * 3.14159265358979 / 180.0;
        const double c = std::fabs(std::cos(th)), s = std::fabs(std::sin(th));
        const double det = c * c - s * s;
        if (std::fabs(det) < 0.1) return;
        const double W = ((double)o.hw * c - (double)o.hh * s) / det;
        const double H = ((double)o.hh * c - (double)o.hw * s) / det;
        if (W <= 0.5 || H <= 0.5) return;
        o.oriented = 1;
        o.ohw = W; o.ohh = H;
        o.rc = std::cos(-th); o.rs = std::sin(-th);
    }

    void turn(int f) {
        if ((f & 3) == 0) return;
        auto rotVec = [&](float& dx, float& dy) {
            double u, v;
            toFrame(f, (double)dx, (double)dy, u, v);
            dx = (float)u; dy = (float)v;
        };
        for (size_t i = 0; i < objs.size(); ++i) {
            for (DynSample& s : samples[i].mut()) {
                double u, v;
                toFrame(f, (double)s.cx, (double)s.cy, u, v);
                s.cx = (float)u; s.cy = (float)v;
                if (f & 1) std::swap(s.hw, s.hh);
            }
            turnObj(objs[i], f);
            baseCy[i] = objs[i].cy;
            if (i < baseTpY.size()) baseTpY[i] = objs[i].tpY;
            baseSy0[i] = (float)objs[i].sy0;
            baseSy1[i] = (float)objs[i].sy1;
            rotVec(trigDx[i], trigDy[i]);
            rotVec(autoDx[i], autoDy[i]);
            for (AutoPart& p : autoParts[i]) rotVec(p.dx, p.dy);
            for (AutoPart& p : touchParts[i]) {
                rotVec(p.dx, p.dy);

                rotVec(p.tdx, p.tdy);
                if ((f & 1) && (p.tmode == 2 || p.tmode == 3))
                    p.tmode = (uint8_t)(5 - p.tmode);
            }
        }
        std::fill(cur.begin(), cur.end(), (size_t)0);
        lastT = -1;
        ++seekEpoch;
    }

    void collect(uint8_t b, double x0, double x1,
                 std::vector<const Obj*>& out, const SupHits* sup = nullptr) const {
        SqTimer tmC(g_sqStats.nsCollect, g_phaseProf);

        if (g_dynDbg < 0 && byBucketN == objs.size() && b < byBucket.size()) {

            auto keeps = [&](uint32_t i) { if (g_unreadDiag && i < udExam.size()) udExam[i] = udCall; if (!on[i] && !objs[i].pendOff && !(objs[i].holdTapX > 0.f)) return false; const Obj& o = objs[i]; return !(o.cx + o.hw < x0 || o.cx - o.hw > x1); };
            if (sqIxUsable(b)) {
                static const bool chk = std::getenv("COLLECTCHECK") != nullptr;
                thread_local std::vector<uint32_t> got;
                got.clear();
                long long looked = 0;
                const Quiet::Ix& X = sq.ix;
                if (b < X.cell.size()) {
                    if (!X.cell[b].empty())
                        for (int c = sqIxCellOf(x0 - kIxHw), c1 = sqIxCellOf(x1 + kIxHw); c <= c1; ++c) for (const uint32_t i : X.cell[b][(size_t)c]) { ++looked; if (keeps(i)) got.push_back(i); }
                    for (const uint32_t i : X.wide[b]) { ++looked; if (keeps(i)) got.push_back(i); }
                }
                for (const uint32_t k : sq.todo) { const uint32_t i = sq.s[k]; if (bucket[i] != b) continue; ++looked; if (keeps(i)) got.push_back(i); }
                for (const uint32_t i : X.hard[b]) { ++looked; if (keeps(i)) got.push_back(i); }
                std::sort(got.begin(), got.end());
                g_sqStats.colIx.fetch_add(1, std::memory_order_relaxed); g_sqStats.colLooked.fetch_add(looked, std::memory_order_relaxed);
                if (chk) {
                    size_t a = 0; bool same = true;
                    for (const uint32_t i : byBucket[b]) { if (!keeps(i)) continue; if (a >= got.size() || got[a] != i) { same = false; break; } ++a; }
                    if (same && a != got.size()) same = false;
                    g_sqStats.colChecked.fetch_add(1, std::memory_order_relaxed);
                    if (!same) {
                        std::printf("collectcheck: MISMATCH t=%d bucket %d window %.3f..%.3f: the index gives %zu objects, the scan differs at place %zu\n", lastT, (int)b, x0, x1, got.size(), a);
                        std::fflush(stdout);
                        std::abort();
                    }
                }
                for (const uint32_t i : got) { out.push_back(&objs[i]); if (g_unreadDiag && i < udRead.size()) udRead[i] = udCall; }
            } else {
                g_sqStats.colScan.fetch_add(1, std::memory_order_relaxed);
                for (const uint32_t i : byBucket[b]) if (keeps(i)) { out.push_back(&objs[i]); if (g_unreadDiag && i < udRead.size()) udRead[i] = udCall; }
            }
            if (sup)
                for (const auto& h : *sup) {
                    const auto it = uidIdx.find(h.first);
                    if (it == uidIdx.end()) continue;
                    const uint32_t i = it->second;
                    if (bucket[i] != b) continue;
                    if (!on[i] && !objs[i].pendOff && !(objs[i].holdTapX > 0.f)) continue;
                    const Obj& o = objs[i];
                    if (!(o.cx + o.hw < x0 || o.cx - o.hw > x1)) continue;
                    if (h.second + o.hw < x0 || h.second - o.hw > x1) continue;
                    out.push_back(&o); if (g_unreadDiag && i < udRead.size()) { udRead[i] = udCall; udExam[i] = udCall; }
                    ++g_supHitAdded;
                }
            return;
        }
        for (size_t i = 0; i < objs.size(); ++i) {
            const Obj& o = objs[i];
            if (g_dynDbg >= 0 && o.uid == g_dynDbg)
                std::printf("dyncollect uid=%d b=%d/%d on=%d cx=%.3f hw=%.3f "
                            "win=[%.1f,%.1f] -> %s\n",
                            o.uid, (int)bucket[i], (int)b, (int)on[i], o.cx,
                            o.hw, x0, x1,
                            (bucket[i] != b || !on[i])          ? "SKIP(bucket/on)"
                            : (o.cx + o.hw < x0 || o.cx - o.hw > x1)
                                ? "SKIP(window)" : "in");
            if (bucket[i] != b || (!on[i] && !o.pendOff && !(o.holdTapX > 0.f))) continue;
            if (o.cx + o.hw < x0 || o.cx - o.hw > x1) continue;
            out.push_back(&o);
        }
    }
};

}
