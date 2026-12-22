#pragma once
#include "dp/tickrate.hpp"
#include "dp/prelude.hpp"

namespace dp {

inline double kSupportTol = 0.01;
constexpr double kDx = 1.29825;

constexpr float kDxF = 1.29825044f;

inline double g_startSpeedMul = 0.0;

inline float dxForSpeedMul(double mul) {
    if (mul < 0.8) return 251.16f / kTicksPerSecondF;
    if (mul < 1.0) return 1.29825044f;
    if (mul < 1.2) return 387.42f / kTicksPerSecondF;
    if (mul < 1.45) return 468.0f / kTicksPerSecondF;
    return 576.0f / kTicksPerSecondF;
}

inline double speedMulForDx(double dxF) {
    if (dxF > 2.2) return 1.6;
    if (dxF > 1.78) return 1.3;
    if (dxF > 1.45) return 1.1;
    if (dxF > 1.15) return 0.9;
    return 0.7;
}

inline uint8_t speedCodeForDx(double dxF) {
    const double mul = speedMulForDx(std::fabs(dxF));
    return (uint8_t)(mul < 0.8 ? 1 : mul < 1.0 ? 2 : mul < 1.2 ? 3 : mul < 1.45 ? 4 : 5);
}
inline float dxForSpeedId(int id) {
    switch (id) {
        case 200: return 251.16f / kTicksPerSecondF;
        case 201: return kDxF;
        case 202: return 387.42f / kTicksPerSecondF;
        case 203: return 468.0f / kTicksPerSecondF;
        case 1334: return 576.0f / kTicksPerSecondF;
        default: return kDxF;
    }
}

inline double ballRotRate(bool mini, bool airborne, double dx) {
    const double S = mini ? 0.8 : 1.0;
    const double V = (dx > 0.0) ? ((double)kDxF / dx) : 1.0;
    const double rate = airborne ? (340.0 / (S * 0.80 * V))
                                 : (120.0 / (S * 0.20 * V));
    return rate / kTicksPerSecond;
}

struct CubePhys { double jump, g; };
inline CubePhys cubePhysFor(float dxF) {
    if (dxF > 1.78f) return {11.230, -0.216};
    if (dxF > 1.45f) return {11.420, -0.215};
    if (dxF > 1.15f) return {11.180, -0.216};

    return {10.620, -0.212};
}
inline double ringScaleFor(float dxF) { return cubePhysFor(dxF).jump / 11.180; }
inline bool isSpeedId(int id) {
    return id == 200 || id == 201 || id == 202 || id == 203 || id == 1334;
}

inline double qVy(double v) { return std::round(v * 1000.0) / 1000.0; }
constexpr double kCubeG = -0.216, kCubeJump = 11.18, kCubeTerm = -15.0;
constexpr double kBallFlip = 3.354;

inline double g_dynHazPad = 0.0;

inline int g_dynSeamGap = 30000;
inline int g_dynSeamCut = 0;
constexpr double kSeamMinPxPerTick = 1.0;

inline int g_fixRadiusCollision = 0;
inline int g_fixGravityBug = 0;
inline int g_fixNegativeScale = 0;
inline int g_fixRobotJump = 0;
inline int g_dynamicLevelHeight = 0;

inline int g_platformerMode = 0;

inline double g_maxPlayY = 1e18;

inline bool g_goalGd = false;
inline double g_endPortalX = 0.0;
inline int g_endPortalFlipX = 0;

inline int g_reverseSync = -1;

inline int g_enablePlayerSqueeze = 0;

constexpr int kRawValuesDefault = 1;
inline int g_rawValues = kRawValuesDefault;

inline double rawQ(double v) { return g_rawValues ? qVy((double)(float)v) : v; }

inline double g_wsMiniR = 2.241, g_wsMiniL = 3.246, g_wsMiniY = 2.1;
inline double g_startRevOff = std::nan(""), g_startRevCarry = std::nan("");

inline bool g_stopJump = true;

inline bool g_reverseTrig = true;

inline bool g_spiderNoExtCol = true;

inline bool g_followTouch = false;

inline int g_tap2Max = 4;

struct SpdSpillNode { int32_t uid; const SpdSpillNode* prev; };
inline std::mutex g_spdSpillMu;

inline std::unordered_map<uint64_t, std::vector<SpdSpillNode*>> g_spdSpillPool;
inline size_t spdSpillCount() {
    std::lock_guard<std::mutex> lk(g_spdSpillMu);
    size_t n = 0;
    for (const auto& kv : g_spdSpillPool) n += kv.second.size();
    return n;
}

inline std::atomic<long long> g_portSeenOverflow{0};

inline int g_startHoldField = -1;

inline int g_heldAll = 1;

inline int g_heldCellCap = 0;

inline int g_heldCellTwins = 0;

inline bool g_sameTick = true;
inline bool sameTickTapMode(uint8_t mode) { return mode == 0 || mode == 2 || mode == 5 || mode == 6; }

inline long long g_solidOrdDbgT0 = -1, g_solidOrdDbgT1 = -1;

inline std::vector<int> g_spentOrb;

inline std::vector<int> g_spentOrb2;

inline bool g_spentGlobal = true;
inline std::vector<uint8_t> g_spentMap1, g_spentMap2;
inline void markSpentGlobal(std::vector<uint8_t>& m, int uid) {
    if (uid < 0 || uid > 4000000) return;
    if ((size_t)uid >= m.size()) m.resize((size_t)uid + 1, 0);
    m[(size_t)uid] = 1;
}

inline bool g_histStatOn = false;
inline std::string g_histStatPath;
struct HistStat {
    int touchMax = 0, touchDrop = 0, portMax = 0, portFull = 0, padMax = 0, padFull = 0;
    int orbFired = 0, orbDrop = 0, orbRefire = 0;

    int padRefire = 0;
};
inline thread_local HistStat g_hist;
inline thread_local std::vector<int> g_histFired;
inline double pinkRingRatio(int mode) {
    return mode == 2 ? 0.77 : mode == 1 ? 0.37 : mode == 3 ? 0.42 : 0.72;
}
inline int g_shiftDbgUid = -1;
inline bool g_shiftDbgDone = false;

inline bool g_portalObbMode = true;

inline bool g_portalObbInv = false;

}
