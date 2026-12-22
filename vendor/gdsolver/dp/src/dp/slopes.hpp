#pragma once
#include "dp/search_key.hpp"

namespace dp {

inline double slopeXOffset(double m, double pHalf) {
    return pHalf * std::tan(std::atan(std::fabs(m)) * 0.5);
}

inline bool slopeIsCeiling(uint8_t dir) {
    return dir == 1 || dir == 3 || dir == 5 || dir == 6;
}

inline bool rampMayVetoSolid(const Obj* R, const Obj* o) {
    if (!(R->hw >= 0.0 && R->hh >= 0.0)) return true;
    const double sx0 = o->cx - o->hw, sx1 = o->cx + o->hw;
    const double sy0 = o->cy - o->hh, sy1 = o->cy + o->hh;
    const double jw = R->hw * 1.2, jh = R->hh * 1.2;
    return R->cx - jw <= sx1 && R->cx + jw >= sx0
        && R->cy - jh <= sy1 && R->cy + jh >= sy0;
}

struct SlopeVetoIndex {
    const std::vector<const Obj*>* near = nullptr;
    const std::vector<const Obj*>* slopes = nullptr;
    std::vector<uint32_t> off;
    std::vector<const Obj*> ramps;
    void build(const std::vector<const Obj*>& nr, const std::vector<const Obj*>& sl) {
        near = &nr;
        slopes = &sl;
        off.assign(nr.size() + 1, 0);
        ramps.clear();
        for (size_t i = 0; i < nr.size(); ++i) {
            off[i] = (uint32_t)ramps.size();
            const Obj* o = nr[i];
            if (o->type != 0) continue;
            for (const Obj* R : sl)
                if (rampMayVetoSolid(R, o)) ramps.push_back(R);
        }
        off[nr.size()] = (uint32_t)ramps.size();
    }
};

inline double playerHalf(uint8_t mode, bool mini) {
    return (mode == 4) ? (mini ? kWaveHalfMini : kWaveHalf)
         : (mode == 6) ? (mini ? kSpiderHalfMini : kSpiderHalf)
                       : (mini ? kMiniHalf : kCubeHalf);
}

}
