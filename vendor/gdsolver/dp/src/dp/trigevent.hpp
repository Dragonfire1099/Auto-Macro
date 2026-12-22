#pragma once

#include <cstdint>

namespace dp {
namespace gdtrig {

enum EventKind : uint8_t {
    kEvCross = 0,
    kEvTouch = 1,
    kEvTap = 2,
    kEvOrb = 3,
    kEvPickup = 4,
    kEvCount = 5,
};

struct Event {
    uint8_t kind = kEvCross;
    int64_t step = 0;
    int32_t uid = -1;
    int32_t group = -1;
    bool on = false;
    bool late = false;
};

inline uint64_t eventHash(const Event& e) {
    auto mix = [](uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); return h * 0xff51afd7ed558ccdULL; };
    uint64_t h = mix(0x45564e54ULL, e.kind);
    h = mix(h, (uint64_t)e.step);
    h = mix(h, (uint64_t)(uint32_t)e.uid);
    h = mix(h, (uint64_t)(uint32_t)e.group);
    h = mix(h, (uint64_t)((e.on ? 1 : 0) | (e.late ? 2 : 0)));
    return h;
}

}
}
