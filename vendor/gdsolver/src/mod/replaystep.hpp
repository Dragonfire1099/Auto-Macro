
#pragma once
#include "mod/playlayer_helpers.hpp"
#include <cmath>

namespace replaystep {

inline double g_acc = 0.0;
inline int g_calls = -1;
inline long long g_lastTick = -1;
constexpr int kMaxCalls = 8;

inline bool active() {
    return g_replayStep > 0 && g_started && !g_sessionOver && g_cfg.fastdt <= 0.f && !g_cfg.dpSolve && botDriving()
           && g_cfg.framedt <= 0.f && !g_paused && !probe::g_pause && !itermap::seeking()
           && !takeover::personDriving() && !g_endzoneBurn;
}

inline float stepSeconds() { return 1.f / (float)g_replayStep; }

inline float feed(float dt) {
    const double step = 1.0 / (double)g_replayStep;

    if (g_lastTick < 0 || (long long)g_tick < g_lastTick) g_acc = 0.0;
    g_lastTick = (long long)g_tick;
    if (g_replayStepDiagDt > 0.f) dt = g_replayStepDiagDt;

    g_acc += (double)dt * (double)g_watchSpeed / (double)(g_slowmo > 1.f ? g_slowmo : 1.f);
    const double cap = step * kMaxCalls * (g_watchSpeed > 1.f ? (double)g_watchSpeed : 1.0);
    if (g_acc > cap) g_acc = cap;
    const int n = (int)std::floor(g_acc / step + 1e-9);
    g_acc -= n * step;
    if (g_acc < 0.0) g_acc = 0.0;
    g_calls = n;
    return n > 0 ? stepSeconds() : 0.f;
}

inline void reset() {
    g_acc = 0.0;
    g_calls = -1;
    g_lastTick = -1;
}

}
