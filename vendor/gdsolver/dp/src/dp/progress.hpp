#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "dp/constants.hpp"

namespace dp {

struct SearchProgress {

    std::atomic<long long> from{0};
    std::atomic<long long> tick{0};

    std::atomic<long long> horizon{0};
    std::atomic<double> x{0.0};
    std::atomic<size_t> alive{0};
    std::atomic<bool> running{false};

    void begin(long long f, long long h) {
        from.store(f, std::memory_order_relaxed);
        horizon.store(h, std::memory_order_relaxed);
        tick.store(f, std::memory_order_relaxed);
        x.store(0.0, std::memory_order_relaxed);
        alive.store(0, std::memory_order_relaxed);
        running.store(true, std::memory_order_release);
    }
    void layer(long long t, double leadX, size_t n) {
        tick.store(t, std::memory_order_relaxed);
        x.store(leadX, std::memory_order_relaxed);
        alive.store(n, std::memory_order_relaxed);
    }
    void end() { running.store(false, std::memory_order_release); }
};

inline SearchProgress g_progress;

inline bool isCheckpointLayer(long long d) {
    if (d == 150 || d == 300 || d == 600 || d == 1200 || d == 2400) return true;
    return d >= 4800 && d % 4800 == 0;
}

struct SearchCheckpoints {
    struct Point {
        long long t0 = 0;
        long long tick = 0;

        std::vector<std::pair<long long, int>> edges;
    };
    std::atomic<bool> enabled{false};

    std::atomic<bool> cancel{false};

    std::atomic<uint64_t> call{0};

    std::atomic<size_t> judged{0};
    std::mutex m;
    std::vector<Point> points;
    uint64_t seq = 0;

    void reset() {
        std::lock_guard<std::mutex> g(m);
        points.clear();
        ++seq;
        call.store(seq, std::memory_order_release);
        judged.store(0, std::memory_order_release);
    }
    void publish(Point p) {
        std::lock_guard<std::mutex> g(m);
        points.push_back(std::move(p));
    }
    size_t published() {
        std::lock_guard<std::mutex> g(m);
        return points.size();
    }

    bool pass(uint64_t c, size_t index) {
        std::lock_guard<std::mutex> g(m);
        if (call.load(std::memory_order_acquire) != c) return false;
        if (index != judged.load(std::memory_order_acquire) || index >= points.size()) return false;
        judged.store(index + 1, std::memory_order_release);
        return true;
    }
};

inline SearchCheckpoints g_check;

inline bool g_phaseProf = false;

struct RotKeyObs { long long groups = 0, kids = 0, keys = 0, mixed = 0, mixedQ = 0, kidsQ = 0, byMode[3] = {0, 0, 0}; };
inline RotKeyObs g_rotKeyObs;

struct Boost2Obs { long long groups = 0, dualKids = 0, up[3] = {0, 0, 0}, keys = 0, keysNoBit = 0, keysCanon = 0; };
inline Boost2Obs g_boost2Obs;

struct Boost1Obs { long long groups = 0, kids = 0, up[3] = {0, 0, 0}, keys = 0, keysNoBit = 0, keysCanon = 0; };
inline Boost1Obs g_boost1Obs;

inline double g_ppSub[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
inline long long g_ppGroups = 0, g_ppParents = 0;
inline std::atomic<long long> g_ppKidNs{0};
inline long long g_ppStepNs = 0, g_ppSerialGroups = 0;

inline std::atomic<long long> g_ppKidSeg[5] = {};
inline std::atomic<long long> g_ppKidStepped{0};
inline long long g_ppSlGcNs = 0;

inline std::atomic<long long> g_ppPrepNs{0}, g_ppPrepCalls{0};

inline std::atomic<long long> g_ppPrepPartNs[10] = {};
struct PpPrepClock {
    std::chrono::steady_clock::time_point t0, last;
    bool on = g_phaseProf;
    PpPrepClock() { if (on) t0 = last = std::chrono::steady_clock::now(); }
    void mark(int k) { if (!on) return; const auto n = std::chrono::steady_clock::now(); g_ppPrepPartNs[k] += std::chrono::duration_cast<std::chrono::nanoseconds>(n - last).count(); last = n; }
    ~PpPrepClock() { if (on) { g_ppPrepNs += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); ++g_ppPrepCalls; } }
};
inline std::chrono::steady_clock::time_point g_ppSubLast;

inline constexpr int kPpStretch = 11;
inline double g_ppStretch[kPpStretch] = {};
inline std::chrono::steady_clock::time_point g_ppStretchLast, g_ppAnyMark;

inline double g_ppPreCopy[6] = {};
struct PpClock { double* sum; std::chrono::steady_clock::time_point t0; explicit PpClock(double* s) : sum(s) { if (sum) t0 = std::chrono::steady_clock::now(); } ~PpClock() { if (sum) *sum += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); } };
inline double g_ppPre[6] = {};
inline long long g_ppPreHashed = 0, g_ppPreGroups = 0;
inline void ppStretch(int k) {
    if (!g_phaseProf) return;
    const auto n = std::chrono::steady_clock::now();
    const auto base = g_ppStretchLast > g_ppAnyMark ? g_ppStretchLast : g_ppAnyMark;
    g_ppStretch[k] += std::chrono::duration<double>(n - base).count();
    g_ppStretchLast = n;
}
inline void ppSubMark(int b) {
    if (!g_phaseProf) return;
    const auto n = std::chrono::steady_clock::now();
    g_ppSub[b] += std::chrono::duration<double>(n - g_ppSubLast).count();
    g_ppSubLast = n;
}

inline double g_ppMain[7] = {0, 0, 0, 0, 0, 0, 0};
inline long long g_ppSupplyNs = 0;
struct LayerProf {
    enum { kMax = 40 };
    std::string path;
    std::FILE* f = nullptr;
    long long search = 0, t = 0;
    double x = 0.0, prev[kMax] = {};
    double ex[8] = {};
    size_t states = 0;
    bool have = false;
    long long call = 0;
    bool callPending = false;
    bool on() const { return !path.empty(); }
    void beginSearch(const char* header) {
        if (!on()) return;
        if (!f) { f = std::fopen(path.c_str(), "w"); if (!f) { path.clear(); return; } std::fprintf(f, "search\tt\tx\tstates\tg_all\tg_dx\tg_trig\tg_frame\tg_fsig\tg_xc\tst_firesig\tst_xcsig\t%s\n", header); }
        if (callPending) { callPending = false; std::fprintf(f, "#call %lld\n", ++call); }
        ++search; have = false;
        std::fprintf(f, "#search %lld\n", search);
    }
    void row(const double* tot, int n) {
        std::fprintf(f, "%lld\t%lld\t%.1f\t%zu", search, t, x, states);
        for (double v : ex) std::fprintf(f, "\t%.0f", v);
        for (int i = 0; i < n && i < kMax; ++i) std::fprintf(f, "\t%.4g", tot[i] - prev[i]);
        std::fputc('\n', f);
        for (double& v : ex) v = 0.0;
    }

    void top(long long tNow, double xNow, size_t statesNow, const double* tot, int n) {
        if (!f) return;
        if (have) row(tot, n);
        for (int i = 0; i < n && i < kMax; ++i) prev[i] = tot[i];
        t = tNow; x = xNow; states = statesNow; have = true;
    }
    void endSearch(const double* tot, int n) {
        if (!f) return;
        if (have) row(tot, n);
        have = false;
        std::fflush(f);
    }
};
inline LayerProf g_layerProf;

enum Verdict {
    VerdictFailed = 0,
    VerdictPartial = 1,
    VerdictSolved = 2,
    VerdictCancelled = 3
};

struct SearchOutcome {
    int verdict = VerdictFailed;

    bool horizonCut = false;
    long long deepT = -1;
    double deepX = -1.0;

    int coinWall = -1;
    long long capHits = -1;

    double capHitX0 = -1.0;

    long long workStates = 0;

    long long cancelT = -1;

    long long resimDead = -1;
    long long resimFirst = -1;
    const char* resimWhy = nullptr;
    int resimKind = -1;

    int resimUid = -1;
    float resimObjX = 0.f, resimObjY = 0.f;
    TouchMask resimTrig{};
    int resimFrame = -1;

    long long replayDiedT = -1;

    long long rejoinT = -1;

    long long rejoinBadT = -1;
    const char* rejoinBadWhy = nullptr;

    long long rejoinRefusedT = -1, rejoinRefusedDieT = -1;
    long long rejoinRefusedN = 0;

    long long rejoinShortT = -1, rejoinShortEndT = -1, rejoinShortN = 0;

    TouchMask needTrigMask{};
    TouchMask needTrigPassed{};

    std::string seedRotQ;

    std::string rotQOrder;

    std::string coinGates;

    std::string coinNoPrune;

    int startRotHit = -1, startRotGiven = -1;
    std::string startRotMiss;

    int trigWinTouch = -1;
    long long trigTotal = 0, trigRelevantN = 0, trigKept = 0,
              trigDroppedRelevant = 0;

    long long trigDroppedBehind = 0, trigDroppedAhead = 0;
    double trigMaxKeptX = 0.0;
    unsigned long long trigMapSig = 0;

    std::string unsupported;

    std::string ladder;
    std::string mixed;
    std::string camy;
    std::string shstep;

    bool planWritten = false;

    long long dumpT = -1;
    std::string dumpStart;
    long long startStateT = -1;

    void reset() {
        verdict = VerdictFailed;
        horizonCut = false;
        deepT = -1; deepX = -1.0; capHits = -1; capHitX0 = -1.0; replayDiedT = -1; cancelT = -1; rejoinT = -1;
        coinWall = -1;
        workStates = 0;
        rejoinBadT = -1; rejoinBadWhy = nullptr;
        rejoinRefusedT = -1; rejoinRefusedDieT = -1; rejoinRefusedN = 0;
        rejoinShortT = -1; rejoinShortEndT = -1; rejoinShortN = 0;
        resimDead = -1; resimFirst = -1; resimWhy = nullptr; resimKind = -1;
        resimUid = -1; resimObjX = 0.f; resimObjY = 0.f; resimTrig = TouchMask{};
        resimFrame = -1;
        needTrigMask = TouchMask{}; needTrigPassed = TouchMask{};
        seedRotQ.clear();
        rotQOrder.clear();
        coinGates.clear();
        coinNoPrune.clear();
        startRotHit = -1; startRotGiven = -1;
        startRotMiss.clear();
        trigWinTouch = -1;
        trigTotal = trigRelevantN = trigKept = trigDroppedRelevant = 0;
        trigDroppedBehind = trigDroppedAhead = 0;
        trigMaxKeptX = 0.0;
        trigMapSig = 0;
        unsupported.clear();
        ladder.clear();
        camy.clear();
    shstep.clear();
        dumpT = -1;
        dumpStart.clear();
        startStateT = -1;
        planWritten = false;
    }
};

inline SearchOutcome g_outcome;

}
