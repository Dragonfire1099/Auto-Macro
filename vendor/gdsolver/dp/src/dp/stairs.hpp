#pragma once
#include "dp/level.hpp"

namespace dp {

;

inline float advanceX(float x, float dxF) { return (float)(x + dxF); }

inline std::ofstream* g_snapOut = nullptr;

}
