
#pragma once
#include <algorithm>
#include <cmath>

namespace dp::gdcam {

inline float groundHeightForMode(int mode, int prevRealMode) {
    for (int guard = 0; guard < 4; ++guard) {
        switch (mode) {
            case 5: case 19: case 26: case 41: return 300.0f;
            case 16: return 240.0f;
            case 23: case 24:
                if (prevRealMode == 23 || prevRealMode == 24) return 270.0f;
                mode = prevRealMode; continue;
            default: return 270.0f;
        }
    }
    return 270.0f;
}

struct CamYPortalIn {
    int mode = 6, prevRealMode = 6;
    bool dual = false;
    int otherMode = 6;
    bool freeMode = false;
    bool limitedBefore = false;
    float portalY = 0.0f;
    bool noSnap = false;
};

struct CamYPortalOut {
    bool enter = false;
    float h = 270.0f, target = 0.0f, dur = 0.5f;
};

inline CamYPortalOut camYPortal(const CamYPortalIn& in) {
    CamYPortalOut o;
    float h = groundHeightForMode(in.mode, in.prevRealMode);
    if (in.dual) {
        if (h == 240.0f) h = 270.0f;
        h = std::max(h, groundHeightForMode(in.otherMode, in.prevRealMode));
    }
    o.h = h;
    o.enter = !in.freeMode && (h != 270.0f || in.mode == 0x21 || in.dual);
    if (!o.enter) return o;
    float bottom = in.portalY - h * 0.5f;
    if (!in.noSnap) bottom = std::floor(bottom / 30.0f) * 30.0f;
    o.target = std::max(90.0f, bottom) + h * 0.5f;
    o.dur = (in.dual || in.limitedBefore) ? 0.4f : 0.5f;
    return o;
}

}
