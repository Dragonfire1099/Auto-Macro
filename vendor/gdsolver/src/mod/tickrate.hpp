#pragma once

#include <string>

namespace tickrate {

inline constexpr int kDefaultTicksPerSecond = 240;

inline int kTicksPerSecondI = kDefaultTicksPerSecond;
inline double kTicksPerSecond = kDefaultTicksPerSecond;
inline float kTicksPerSecondF = (float)kDefaultTicksPerSecond;

inline bool g_verified = true;
inline std::string g_note;

inline bool verified() { return g_verified; }

inline void set(int tps) {
    kTicksPerSecondI = tps;
    kTicksPerSecond = (double)tps;
    kTicksPerSecondF = (float)tps;
}

}
