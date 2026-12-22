#pragma once

namespace dp {

inline constexpr int kDefaultTicksPerSecond = 240;

inline int kTicksPerSecondI = kDefaultTicksPerSecond;
inline double kTicksPerSecond = kDefaultTicksPerSecond;
inline float kTicksPerSecondF = (float)kDefaultTicksPerSecond;

inline double kSubstepsPerFrame = kDefaultTicksPerSecond / 60.0;

inline bool tickRateIsDefault() { return kTicksPerSecondI == kDefaultTicksPerSecond; }

inline void setTickRate(int tps) {
    kTicksPerSecondI = tps;
    kTicksPerSecond = (double)tps;
    kTicksPerSecondF = (float)tps;
    kSubstepsPerFrame = (double)tps / 60.0;
}

}
