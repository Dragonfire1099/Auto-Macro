#pragma once

#include <cstdint>

namespace dp {
namespace gdtrig {

inline uint64_t wkMix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; }

inline uint64_t xgateHash(int uid, bool fired) { return wkMix(wkMix(0x58474154ULL, (uint64_t)(uint32_t)uid), fired ? 1u : 0u); }
inline uint64_t xgateAdd(uint64_t xg, int uid, bool fired) { return xg + xgateHash(uid, fired); }

struct TogBits {
    uint64_t w[2] = {0, 0};
    bool differs(int i) const { return (w[(i >> 6) & 1] >> (i & 63)) & 1u; }
    void set(int i, bool on, bool initialOn) {
        const uint64_t m = 1ULL << (i & 63);
        if (on != initialOn) w[(i >> 6) & 1] |= m; else w[(i >> 6) & 1] &= ~m;
    }
    uint64_t digest() const { return wkMix(wkMix(0x544f4742ULL, w[0]), w[1]); }
    bool operator==(const TogBits& o) const { return w[0] == o.w[0] && w[1] == o.w[1]; }
};

}
}
