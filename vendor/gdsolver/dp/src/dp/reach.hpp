
#pragma once
#include <atomic>
#include <cstdio>

namespace reachc {
enum Id { areaadd, holdrecboxasked, noplaceturned_level, noplaceturned_calls, noplaceturned_movers, xlockcover, camboundcover, camboundasked, camboundcertainlevel, camboundybound, N };
inline const char* const kName[N] = {"areaadd", "holdrecboxasked", "noplaceturned_level", "noplaceturned_calls", "noplaceturned_movers", "xlockcover", "camboundcover", "camboundasked", "camboundcertainlevel", "camboundybound"};
}
inline bool g_reachOn = false;
inline std::atomic<long long> g_reachCnt[reachc::N];
inline void reachHit(reachc::Id id) { if (g_reachOn) g_reachCnt[id].fetch_add(1, std::memory_order_relaxed); }
inline bool reachIf(reachc::Id id, bool c) { if (c && g_reachOn) g_reachCnt[id].fetch_add(1, std::memory_order_relaxed); return c; }

inline std::atomic<int> g_npFirstSet{0};
inline long long g_npFirstT = -1; inline int g_npFirstFrame = 0, g_npFirstUid = 0; inline double g_npFirstX = 0.0;
inline void reachFirstTurned(long long t, int frame, int uid, double x) {
    if (!g_reachOn) return;
    int z = 0;
    if (g_npFirstSet.compare_exchange_strong(z, 1)) { g_npFirstT = t; g_npFirstFrame = frame; g_npFirstUid = uid; g_npFirstX = x; g_npFirstSet.store(2); }
}
inline int g_npLevelUid = 0, g_npLevelFrame = 0; inline double g_npLevelX = 0.0;
inline void reachPrintFirst() { if (g_npLevelUid) std::printf(" reachfirst:noplaceturned_level uid=%d x=%.1f frame=%d", g_npLevelUid, g_npLevelX, g_npLevelFrame); if (g_npFirstSet.load() == 2) std::printf(" reachfirst:noplaceturned t=%lld frame=%d uid=%d x=%.1f", g_npFirstT, g_npFirstFrame, g_npFirstUid, g_npFirstX); }
inline void reachReset() { for (int i = 0; i < reachc::N; ++i) g_reachCnt[i].store(0, std::memory_order_relaxed); g_npFirstSet.store(0); g_npLevelUid = 0; }
