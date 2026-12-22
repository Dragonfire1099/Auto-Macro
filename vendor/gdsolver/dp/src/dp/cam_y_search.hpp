
#pragma once
#include "dp/tickrate.hpp"
#include <cmath>
#include "dp/cam_y.hpp"
#include "dp/cam_y_obs.hpp"
#include "dp/cam_y_portal.hpp"
#include "dp/cam_y_static.hpp"
#include "dp/state.hpp"
#include "dp/bands.hpp"
#include "dp/modifiers.hpp"
#include "dp/search_key.hpp"

namespace dp {

inline void camyChildBegin() { g_camyEv.valid = false; }

struct CamyStateOut { float camY = 0.0f; uint8_t camPortal = 0; float camTwStart = 0.0f; float camDy = -1e30f, camTan = -1e30f; bool unk = false; };

inline int camyModeId(int mode) {
    switch (mode) { case 1: return 5; case 2: return 16; case 3: return 19; case 4: return 26; case 5: return 27; case 6: return 33; case 7: return 41; default: return 6; }
}

inline CamyStateOut camyStepState(float pCamY, uint8_t pCp, float pStart, float pDy, float pTan, double pY, const State& c, double cwy, const CamYGroup& g, const CamyPortalEv* ev, long long t, float maxPlayY, float refY) {
    CamyStateOut o;
    const gdcam::CamYTick yt = g.valid ? g.tick : gdcam::CamYTick{};
    const float zp = g.valid ? g.zoomPrev : 1.0f, op = g.valid ? g.offYPrev : 0.0f;
    bool unk = !g.valid;
    const bool unseeded = pCamY < -0.5f;
    if (unseeded) pCamY = 0.0f;
    const float centrePrev = pCamY + 160.0f / zp - op;
    uint8_t cp = pCp; float start = pStart; bool exitSnap = false, entered = false;
    float tan = pTan; bool known1914 = false; gdcam::CamYTween tw1914;
    if (yt.staticY) {
        cp = 254;
        ++g_camyObs.staticTicks; if (!yt.st.tgtKnown) ++g_camyObs.staticTgtUnk;
        if (yt.yev) { start = centrePrev; tan = (unseeded || yt.tw != 1.0f || pDy < -1e29f) ? -1e30f : pDy * kTicksPerSecondF; }
        const bool rest = tan > 1e29f;
        known1914 = rest ? (yt.tw == 1.0f && !yt.unkCam) : (tan > -1e29f && yt.st.tgtKnown && yt.tw == 1.0f && !yt.unkCam);
        unk = !known1914;
        if (known1914) { tw1914.follow = yt.st.follow; tw1914.bezier = yt.st.bez; tw1914.dur = yt.st.dur; tw1914.speed = yt.st.speed; tw1914.tangent = tan; tw1914.bz = yt.st.bz; tw1914.target = yt.st.tgtY; tw1914.ease = yt.st.ease; tw1914.easeRate = yt.st.easeRate; }
    }
    else if (cp == 254) { cp = 0; exitSnap = true; tan = -1e30f; }
    if (ev && ev->valid && ev->t == t) {
        if (ev->leave) { if (cp != 254) cp = 0; }
        else if (cp != 254) {
            gdcam::CamYPortalIn pi; pi.mode = camyModeId(ev->mode); pi.prevRealMode = pi.mode; pi.dual = ev->dual; pi.otherMode = 6; pi.freeMode = ev->freeMode;
            pi.limitedBefore = cp != 0; pi.portalY = ev->y; pi.noSnap = false;
            const gdcam::CamYPortalOut po = gdcam::camYPortal(pi);
            if (po.enter) { cp = po.dur < 0.45f ? 128 : 0; start = centrePrev; entered = true; }
            else cp = 0;
        }
    }
    gdcam::CamYIn ci;
    ci.y = (float)cwy; ci.pointY = (float)cwy;
    ci.upsideDown = c.flip != 0 && c.frame == 0; ci.rotated = c.frame != 0;
    const bool f1 = c.mode == 1 || c.mode == 3 || c.mode == 4 || c.mode == 7;
    ci.flierNo9c3_9c6 = !f1; ci.flier = f1 || c.mode == 2 || c.mode == 6;
    ci.zoom = yt.zoom; ci.zoomPrev = zp; ci.offY = yt.offY; ci.offYPrev = op; ci.tw = yt.tw; ci.k2cc = 0.5f; ci.rate2d0 = 10.0f;
    ci.xgate = true; ci.defY = 0.0f; ci.top37a8 = maxPlayY; ci.edgeT = yt.edgeTGrp; ci.edgeB = yt.edgeBGrp;
    if (yt.edgeTGrp > 0 || yt.edgeBGrp > 0 || yt.unkCam) unk = true;
    bool snap = unseeded || exitSnap;
    bool staticOn = false;
    if (cp == 254) {
        staticOn = true;
        if (known1914 && tan > 1e29f) { ci.staticY = start; ci.staticStart = start; ci.staticTarget = start; ci.staticRate = 1.0f; }
        else if (known1914) { float r = 1.0f; ci.staticY = gdcam::camYStaticPointAt(tw1914, start, yt.k, yt.st.tgtY, &r); ci.staticStart = start; ci.staticTarget = yt.st.tgtY; ci.staticRate = r; }
        else { unk = true; ci.staticY = centrePrev; ci.staticStart = centrePrev; ci.staticTarget = centrePrev; ci.staticRate = 1.0f; }
    } else if (cp != 0 || entered) {
        const int k0 = entered ? 0 : (int)(cp & 127);
        const int k = k0 + 1 < 120 ? k0 + 1 : 120;
        gdcam::CamYPortalIn pi; pi.mode = camyModeId(c.mode); pi.prevRealMode = pi.mode; pi.dual = c.dual != 0; pi.otherMode = 6; pi.portalY = refY; pi.limitedBefore = (cp & 128) != 0;
        pi.portalY = refY;
        const gdcam::CamYPortalOut po = gdcam::camYPortal(pi);
        if (!po.enter) cp = 0;
        else {
            const double D = ((cp & 128) ? 0.4 : 0.5) * kTicksPerSecond;
            const float u = (float)std::min(1.0, (double)k / D);
            const float e = gdtrig::eased(u, 1, 2.0f);
            ci.staticY = start + (po.target - start) * e; ci.staticStart = start; ci.staticTarget = po.target; ci.mode2ec = po.h; ci.b310 = true; ci.staticRate = 1.0f;
            staticOn = true; cp = (uint8_t)((cp & 128) | k);
        }
    }
    ci.staticOn = staticOn;

    if (!snap && !staticOn && c.frame == 0 && std::fabs(cwy - pY) > 20.0) { const double cy = pCamY; if (320.0 + cy + 90.0 < cwy || cy - 90.0 > cwy) snap = true; }
    ci.snap = snap;
    gdcam::CamYState st; st.camY = pCamY;
    o.camY = gdcam::camYStep(st, ci);
    o.camPortal = cp; o.camTwStart = start; o.camDy = unseeded ? -1e30f : o.camY - pCamY; o.camTan = tan; o.unk = unk;
    return o;
}

inline void camyWriteBand(State& c, const CamyStateOut& so, float zoom, float offY, long long t) {
    if (g_camyBand && so.camPortal != 254) {

        if (!bandClamps(c) || c.bandOffY > 1e29f || !(offY < 1e29f)) return;
        if ((c.bandBranch & kBandFreeKnown) && (c.bandBranch & kBandFree)) return;
        if (c.bandBranch & kBandAnchorA) return;
        if (!(c.bandCeil < 1e8f) || !(c.bandCeil > c.bandFloor) || !(c.bandFloor > 90.0005f)) return;

        { double fl = 0.0, ce = 0.0; if ((g_bandTrackEnd < 0 || t <= g_bandTrackEnd) && bandTrackRowAt(t, fl, ce)) return; }
        const float d = offY - c.bandOffY;
        if (d == 0.0f) return;
        if (!(c.bandFloor + d > 90.0f)) return;
        c.bandFloor += d; c.bandCeil += d; c.bandOffY = offY;
        ++g_camyObs.bandWritesB;
        return;
    }
    if (!g_camyBand || so.camPortal != 254 || so.unk || !(zoom > 0.0f) || !bandClamps(c)) return;
    if ((c.bandBranch & kBandFreeKnown) && (c.bandBranch & kBandFree)) return;

    { double fl = 0.0, ce = 0.0; if ((g_bandTrackEnd < 0 || t <= g_bandTrackEnd) && bandTrackRowAt(t, fl, ce)) return; }

    const bool have = c.bandCeil < 1e8f && c.bandCeil > c.bandFloor;
    const double Hmode = (double)gdcam::groundHeightForMode(camyModeId(c.mode), camyModeId(c.mode));
    const double H = have ? (double)(g_freeModeCol ? (double)c.bandCeil - (double)c.bandFloor : kBandBase) : Hmode;
    const double p = bandProgress(c.bandAnim);
    const double L1 = (kBandRetracted - H) * p / 2.0;
    const double fl = std::max(90.0, (L1 - 1.0) / (double)zoom + (double)so.camY);
    const double h = have ? (double)c.bandCeil - (double)c.bandFloor : Hmode;
    c.bandFloor = (float)fl; c.bandCeil = (float)(fl + h);
    c.bandBranch = (uint8_t)((c.bandBranch | 1) & ~2);
    ++g_camyObs.bandWrites;
}

inline void camyChild(const State& parent, State& child, long long t, const CamYGroup& g, float maxPlayY) {
    ++g_camyObs.kidSteps;
    if (!g.valid) ++g_camyObs.noTick;
    else if (g.t != t) ++g_camyObs.stampMiss;
    else { ++g_camyObs.tickOk; if (g.tick.staticY) ++g_camyObs.tick1914; }
    const CamyPortalEv* ev = nullptr;
    if (g_camyEv.valid) { if (g_camyEv.t != t) ++g_camyObs.evStale; else { ++g_camyObs.evUsed; ev = &g_camyEv; } }
    const CamYGroup gu = (g.valid && g.t == t) ? g : CamYGroup{};
    const CamyStateOut so = camyStepState(parent.camY, parent.camPortal, parent.camTwStart, parent.camDy, parent.camTan, (double)parent.y, child, (double)child.y, gu, ev, t, maxPlayY, (float)child.bandRefY);
    child.camY = so.camY; child.camPortal = so.camPortal; child.camTwStart = so.camTwStart; child.camDy = so.camDy; child.camTan = so.camTan;
    camyWriteBand(child, so, gu.valid ? gu.tick.zoom : 1.0f, (gu.valid && !gu.tick.unkOff) ? gu.tick.offY : 1e30f, t);
    ++g_camyObs.stepped; if (so.unk) ++g_camyObs.unkTicks;
    g_camyEv.valid = false;
}

}
