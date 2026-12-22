#pragma once

#include "dp/object.hpp"
#include "dp/shadow.hpp"

namespace dp {

inline float shadowSpeedOf(float dx) {
    const float tab[5][2] = {{1.0465f, 0.7f}, {1.29825f, 0.9f}, {1.6143f, 1.1f}, {1.9096f, 1.3f}, {2.3438f, 1.6f}};
    int best = 1;
    float bd = 1e9f;
    for (int i = 0; i < 5; ++i) { const float d = std::fabs(dx - tab[i][0]); if (d < bd) { bd = d; best = i; } }
    return tab[best][1];
}

;

}
