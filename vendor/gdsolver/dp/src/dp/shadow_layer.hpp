
#pragma once
#include "dp/collide.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace dp {
namespace gdcol {

struct ShadowLayer {

    bool freeMode = false;
    bool noSnap = false;
    bool dual = false;
    bool bandOn = false;
    bool animEvent = false, animIn = false;
    float centre = 0.0f;
    float height = 0.0f;
    bool heightKnown = false;
    int lastMode = -1;
    int lastPortalUid = -1;
    float lastPortalY = 0.0f;
    bool lastPortalKnown = false;
    float w764 = 0.0f;
    bool w764Known = false;

    static float heightFor(int type, int lastMode) {
        switch (type) {
        case 5: case 0x13: case 0x1a: case 0x29: return 300.0f;
        case 0x10: return 240.0f;
        case 0x17: case 0x18:
            if (lastMode == 0x17 || lastMode == 0x18 || lastMode < 0) return 270.0f;
            return heightFor(lastMode, -1);
        default: return 270.0f;
        }
    }

    static void bandB(float centre, float H, float zoom, float camOffY, float& mn, float& mx) {
        float v = (centre - (H * 0.5f) / zoom) + camOffY;
        mn = 90.0f;
        if (90.0f <= v) mn = v;
        mx = mn + H / zoom;
    }

    void seed(bool fm, bool ns, bool du, bool on, float c308, float w, float zoom, float camOffY, bool branchA, float gdMin, float gdMax) {
        freeMode = fm; noSnap = ns; dual = du; bandOn = on; centre = c308; w764 = w; w764Known = true;
        heightKnown = false;
        if (!branchA) {
            for (float H : {300.0f, 270.0f, 240.0f, 0.0f}) {
                float a, b;
                bandB(c308, H, zoom, camOffY, a, b);
                if (std::memcmp(&a, &gdMin, 4) == 0 && std::memcmp(&b, &gdMax, 4) == 0) { height = H; heightKnown = true; break; }
            }
        }
    }
    void animateIn(float H, float y) {
        float v = y - H * 0.5f;
        if (!noSnap) v = std::floor(v / 30.0f) * 30.0f;
        float lo = 90.0f;
        if (90.0f <= v) lo = v;
        centre = lo + H * 0.5f;
        height = H; heightKnown = true;
        bandOn = true;
    }

    void updateDualGround(int type, float y, bool yKnown) {
        if (type != 0x17 && type != 0x18) lastMode = type;
        const float H = heightFor(type, lastMode);
        if (!freeMode && (H != 270.0f || type == 0x21 || dual)) {
            animEvent = true; animIn = true;
            if (dual || !yKnown) { heightKnown = false; bandOn = true; return; }
            animateIn(H, y);
        } else {
            animEvent = true; animIn = false;
            bandOn = false;
        }
    }

    void modePortal(int type, int uid, float startY, bool free, bool noSnapByte, bool bandHold = false) {
        freeMode = free; noSnap = noSnapByte;
        lastPortalUid = uid; lastPortalY = startY; lastPortalKnown = true;
        if (!bandHold) updateDualGround(type, startY, true);
    }

    void dualPortal(bool on, float startY, bool free, bool noSnapByte, int p1ModeType) {
        if (dual == on) return;
        dual = on;
        if (on) {
            freeMode = free; noSnap = noSnapByte;
            heightKnown = false;
            (void)startY;
            return;
        }
        freeMode = free; noSnap = noSnapByte;
        updateDualGround(p1ModeType, lastPortalY, lastPortalKnown);
    }

    void zoomTrigger(int p1ModeType) {
        if (!bandOn) return;
        updateDualGround(p1ModeType, lastPortalY, lastPortalKnown);
    }

    void freeModeTrigger(bool free) {
        const bool changed = freeMode != free;
        freeMode = free;
        if (changed && lastMode >= 0) updateDualGround(lastMode, lastPortalY, lastPortalKnown);
    }

    static int modeTypeOf(const Mem& P) {
        if (P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing)) return 5;
        if (P.u8(po::ModeBall)) return 0x10;
        if (P.u8(po::ModeSpider)) return 0x21;
        return 6;
    }

    bool flipped = false;
    float flipAmt = 0.0f;
    bool flipKnown = false;
    bool flipTween = false;
    float flipFrom = 0.0f, flipTo = 0.0f, flipEl = 0.0f;
    void seedFlip(bool on, float amt) {
        flipped = on; flipAmt = amt; flipTween = false;
        flipKnown = amt == 0.0f || amt == 1.0f;
    }
    void mirrorPortal(bool on, bool instant) {
        if (flipped == on) return;
        flipped = on;
        const float target = on ? 1.0f : 0.0f;
        if (instant) { flipAmt = target; flipTween = false; return; }
        if (flipAmt == 0.0f || flipAmt == 1.0f) flipAmt = on ? 1e-05f : 0.99999f;

        flipFrom = flipAmt; flipTo = target; flipEl = 0.0f; flipTween = true;
    }
    static float easeInOut(float u, float rate) {
        u = u * 2.0f;
        if (u < 1.0f) return 0.5f * std::pow(u, rate);
        return 1.0f - 0.5f * std::pow(2.0f - u, rate);
    }
    void advanceFlip(float stepSeconds) {
        if (!flipTween) return;
        flipEl = flipEl + stepSeconds;
        float u = flipEl / 0.4f;
        if (u >= 1.0f) { flipAmt = flipTo; flipTween = false; return; }
        flipAmt = flipFrom + (flipTo - flipFrom) * easeInOut(u, 1.2f);
    }

    bool band(float zoom, float camOffY, bool branchA, float& mn, float& mx) const {
        if (branchA || dual || !heightKnown) return false;
        bandB(centre, height, zoom, camOffY, mn, mx);
        return true;
    }
};

}
}
