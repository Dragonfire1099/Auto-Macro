#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace dp {
namespace gdtrig {

inline uint64_t camMix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; }

inline uint64_t dxHistStep(uint64_t hist, float parentDx, float kidDx, double parentX, double kidX, long long t) {
    if (kidDx > 0.f && kidDx != parentDx) {
        uint32_t db; std::memcpy(&db, &kidDx, 4);
        return camMix(camMix(camMix(hist, 1u), (uint64_t)t), db);
    }
    const double lim = 8.0 * (kidDx > 1.f ? (double)kidDx : 1.0);
    const double adv = kidX - parentX;
    if (adv > lim || adv < -lim) {
        float xf = (float)kidX; uint32_t xb; std::memcpy(&xb, &xf, 4);
        return camMix(camMix(camMix(hist, 2u), (uint64_t)t), xb);
    }
    return hist;
}

struct KeyCount { long long k = 0, kd = 0; };
inline KeyCount countKeys(const std::vector<std::pair<uint64_t, uint64_t>>& kh) {
    KeyCount c;
    std::vector<uint64_t> a, b;
    a.reserve(kh.size()); b.reserve(kh.size());
    for (const auto& p : kh) { a.push_back(p.first); b.push_back(camMix(p.first, p.second)); }
    std::sort(a.begin(), a.end()); a.erase(std::unique(a.begin(), a.end()), a.end());
    std::sort(b.begin(), b.end()); b.erase(std::unique(b.begin(), b.end()), b.end());
    c.k = (long long)a.size(); c.kd = (long long)b.size();
    return c;
}

}
}
