#pragma once

#include "mod/itermap.hpp"

namespace p1 {

inline void censusInto(cocos2d::CCNode* n, int depth, std::map<std::string, int>& out) {
    if (!n || depth > 3) return;
    const char* kind = "other";

    if (geode::cast::typeinfo_cast<PlayerObject*>(n))                      kind = "PlayerObject";
    else if (geode::cast::typeinfo_cast<GameObject*>(n))                   kind = "GameObject";
    else if (geode::cast::typeinfo_cast<cocos2d::CCParticleSystem*>(n))    kind = "Particle";
    else if (geode::cast::typeinfo_cast<CCCircleWave*>(n))                 kind = "CircleWave";
    else if (geode::cast::typeinfo_cast<cocos2d::CCSpriteBatchNode*>(n))   kind = "BatchNode";
    else if (geode::cast::typeinfo_cast<cocos2d::CCLabelBMFont*>(n))       kind = "Label";
    else if (geode::cast::typeinfo_cast<cocos2d::CCSprite*>(n))            kind = "Sprite";
    else if (geode::cast::typeinfo_cast<cocos2d::CCLayer*>(n))             kind = "Layer";
    ++out[kind];
    auto* kids = n->getChildren();
    if (!kids) return;
    for (unsigned i = 0; i < kids->count(); ++i)
        censusInto(static_cast<cocos2d::CCNode*>(kids->objectAtIndex(i)), depth + 1, out);
}

inline std::string fxCensus(const char* tag) {
    std::map<std::string, int> c;
    if (auto* pl = PlayLayer::get()) censusInto(pl, 0, c);
    std::string s = std::string("fxcensus[") + tag + "]";
    for (auto& kv : c) s += " " + kv.first + "=" + std::to_string(kv.second);
    return s;
}

inline bool g_fxSweep = true;
inline long long g_fxSwept = 0;
inline void collectCircleWaves(cocos2d::CCNode* n, int depth,
                               std::vector<CCCircleWave*>& out) {
    if (!n || depth > 3) return;
    auto* kids = n->getChildren();
    if (!kids) return;
    for (unsigned i = 0; i < kids->count(); ++i) {
        auto* k = static_cast<cocos2d::CCNode*>(kids->objectAtIndex(i));
        if (auto* cw = geode::cast::typeinfo_cast<CCCircleWave*>(k)) out.push_back(cw);
        else collectCircleWaves(k, depth + 1, out);
    }
}
inline void sweepCircleWaves() {
    auto* pl = PlayLayer::get();
    if (!pl) return;
    std::vector<CCCircleWave*> waves;
    collectCircleWaves(pl, 0, waves);
    for (auto* cw : waves) {

        cw->retain();
        if (cw->m_delegate) cw->m_delegate->circleWaveWillBeRemoved(cw);
        cw->m_delegate = nullptr;
        cw->removeFromParentAndCleanup(true);
        cw->autorelease();
        ++g_fxSwept;
    }
}

inline long long g_visitAVs = 0;
inline long long g_visAVs = 0;

inline long long g_reentrantUpdates = 0;

inline long long g_unfocusPauseBlocked = 0;
inline void logVisitCrashSwallowed() {
    static int s_count = 0;
    ++g_visitAVs;
    if (++s_count <= 5)
        log::warn("GJBaseGameLayer::visit access violation swallowed ({}), frame skipped",
                  s_count);
}

inline constexpr int UI_MODE_NORMAL = 0;
inline constexpr int UI_MODE_REPLAY = 1;
inline constexpr int UI_MODE_SOLVE = 2;
inline constexpr int UI_MODE_COUNT = 3;

inline const char* uiModeName(int m) {
    switch (m) {
        case UI_MODE_REPLAY: return "Replay";
        case UI_MODE_SOLVE: return "Generate";
        default: return "Normal";
    }
}

inline int g_uiMode = UI_MODE_NORMAL;

inline bool g_uiCoins = false;

inline bool g_uiGlitch = false;

inline constexpr int UI_GLITCH_OFF = 0;
inline constexpr int UI_GLITCH_ONLY = 1;
inline constexpr int UI_GLITCH_WAVE = 2;
inline constexpr int UI_GLITCH_COUNT = 3;
inline const char* uiGlitchName(int g) {
    switch (g) {
        case UI_GLITCH_ONLY: return "Glitches only";
        case UI_GLITCH_WAVE: return "Glitches + wave";
        default: return "Off";
    }
}
inline int g_uiGlitchMode = UI_GLITCH_OFF;

inline bool g_uiSecSolve = true;

inline bool g_uiReplayStep = false;

inline constexpr int UI_SEARCH_DP = 0;
inline constexpr int UI_SEARCH_BEAM = 1;
inline constexpr int UI_SEARCH_MONTECARLO = 2;
inline constexpr int UI_SEARCH_COUNT = 3;
inline const char* uiSearchName(int s) {
    switch (s) {
        case UI_SEARCH_BEAM: return "Beam";
        case UI_SEARCH_MONTECARLO: return "Monte Carlo";
        default: return "DP";
    }
}
inline const char* uiSearchCfg(int s) {
    switch (s) {
        case UI_SEARCH_BEAM: return "beam";
        case UI_SEARCH_MONTECARLO: return "montecarlo";
        default: return "dp";
    }
}
inline int g_uiSearch = UI_SEARCH_DP;

inline const void* g_uiArmedLevel = nullptr;

inline bool g_takeSolveReq = false;

inline bool g_testUiMenu = false;
inline std::vector<std::pair<double, int>> g_testKeys;
inline bool g_logTakeLayer = false;
inline int g_testBtn = 0;
inline bool g_testClear = false;
inline bool g_testShot = false;

inline bool g_testPracticeSync = false;
inline bool g_latchOff = false;
inline unsigned g_tkAfterCalls = 0;

inline bool g_secPauseReq = false, g_secUserPause = false, g_secPauseBypass = false;
inline double g_testSecResumeS = 0.0;
inline unsigned g_plInits = 0;
inline int g_switchOverlay = 1;
inline int g_takeoverBtn = 1;
inline bool g_bootClose = true;
inline bool g_bootSkip = true;
inline std::set<std::string> g_bootDiscarded;
inline bool g_t285 = false;
inline std::chrono::steady_clock::time_point g_t285T0{}, g_t285Last{};
inline void t285Start(const char* what) {
    if (!g_t285) return;
    g_t285T0 = g_t285Last = std::chrono::steady_clock::now();
    geode::log::info("T285 +0 ms (0 ms since the key): {}", what);
}
inline void t285Mark(const char* what) {
    if (!g_t285) return;
    const auto n = std::chrono::steady_clock::now();
    geode::log::info("T285 +{} ms ({} ms since the key): {}", (long long)std::chrono::duration_cast<std::chrono::milliseconds>(n - g_t285Last).count(), (long long)std::chrono::duration_cast<std::chrono::milliseconds>(n - g_t285T0).count(), what);
    g_t285Last = n;
}
inline std::string g_pendingToast;
inline std::string g_uiTakeoverPlan;

inline std::string g_uiSeedPlan;
inline long long g_uiHumanPin = -1;
inline long long g_humanPin = -1;
inline std::vector<std::pair<long long, long long>> g_humanRanges;
inline void (*g_takeClearHook)() = nullptr;
inline void (*g_takeToSolverHook)(bool keepHuman) = nullptr;

inline bool g_realtimeOverride = false;

inline float vtimeNow() {
    if (g_vtime > 0.f) return g_vtime;
    if (g_vtime < 0.f && g_cfg.fastdt > 0.f && !g_realtimeOverride) return g_cfg.fastdt;
    return 0.f;
}

inline long long g_watchAtTick = 0;

inline float g_watchAtX = 0.f;

inline long long g_watchBackTicks = 0;
inline long long g_watchStartTick = -1;

inline double g_watchAfterSec = 0.0;

inline double g_watchCycleSec = 0.0;
inline double g_watchCycleLast = -1.0;
inline long long g_watchFlips = 0;

}
