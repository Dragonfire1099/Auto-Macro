
#pragma once
#include "dp/tickrate.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include "dp/cam_model.hpp"
#include "dp/cam_y.hpp"
#include "dp/cam_y_obs.hpp"
#include "dp/cam_y_portal.hpp"
#include "dp/cam_y_static.hpp"

namespace dp {

struct CamyTickIn {
    long long t = 0;
    double x = 0.0, y = 0.0;
    int mode = 0;
    bool flip = false, dual = false;
    int frame = 0;
};

struct CamyOut {
    float camY = 0.0f, zoom = 1.0f, offY = 0.0f;
    int src = 0;
    bool unk = false;
};

class CamyRun {
public:
    gdcam::CamModel M;
    gdcam::CamState cs;
    bool haveLevel = false;
    float maxPlayY = 0.0f;
    float camY = 0.0f, zoomPrev = 1.0f, offYPrev = 0.0f, prevCand = 0.0f;
    bool first = true, seeded = false;
    double lastY = 0.0;
    int src = 0;
    bool exitSnap = false;
    float camDy = -1e30f;
    float st1914Start = 0.0f, st1914Tan = 0.0f; bool st1914Known = false;
    gdcam::CamYStatic pst;
    float pTarget = 0.0f, pH = 270.0f;
    bool pDual = false;
    long long evUsed = 0, evStampMiss = 0, ticks = 0, unkTicks = 0, srcTicks[3] = {0, 0, 0};
    gdcam::CamYTick dbgYt; float dbgZp = 1.0f, dbgOp = 0.0f;

    float seedZoom = -1.0f, seedOff = 0.0f;
    float restPt = -1e30f; bool restOn = false;
    bool seedStatic = false; float sdStart = 0.0f, sdTarget = 0.0f, sdCur = 0.0f, sdDur = 0.5f, sdH = 270.0f;
    bool prerolled = false;

    void preroll(const std::vector<std::pair<int, double>>& track, long long t0) {
        if (!haveLevel || track.empty()) return;
        float zx = 1.0f; long long n = 0;
        for (const auto& r : track) { if (r.first >= t0) break; M.step(cs, r.second, &zx, nullptr, r.second, std::nan("")); ++n; }
        if (n > 0) prerolled = true;
    }
    bool begin(const std::string& levelFile, double maxPlayYv, double startCamY = -1e30, const std::string& staticSeed = std::string()) {
        if (!staticSeed.empty() && std::sscanf(staticSeed.c_str(), "%f,%f,%f,%f,%f", &sdStart, &sdTarget, &sdCur, &sdDur, &sdH) == 5) seedStatic = true;
        maxPlayY = (float)maxPlayYv;
        if (startCamY > -1e29) { camY = (float)startCamY; first = false; seeded = true; }
        haveLevel = !levelFile.empty() && M.load(levelFile);
        return haveLevel;
    }

    static int portalModeId(int mode) {
        switch (mode) { case 1: return 5; case 2: return 16; case 3: return 19; case 4: return 26; case 5: return 27; case 6: return 33; case 7: return 41; default: return 6; }
    }

    CamyOut step(const CamyTickIn& in, CamyPortalEv* ev) {
        ++ticks;
        gdcam::CamYTick yt; float zx = 1.0f;
        if (haveLevel && seeded && !prerolled && seedZoom > 0.0f) { cs.zoom.v = seedZoom; cs.zoomY.v = seedZoom; cs.offY.v = seedOff; }
        if (haveLevel) M.step(cs, in.x, &zx, &yt, in.x, in.y);
        const bool anchorTick = seeded;
        const float zpBefore = zoomPrev, opBefore = offYPrev;
        if (seeded) { zoomPrev = yt.zoom; offYPrev = yt.offY; lastY = in.y; seeded = false; yt.yev = false; src = yt.staticY ? 2 : 0; }
        bool unk = false;
        dbgYt = yt; dbgZp = anchorTick ? yt.zoom : zpBefore; dbgOp = anchorTick ? yt.offY : opBefore;
        if (seedStatic) {
            seedStatic = false;
            if (!yt.staticY) {
                gdcam::CamYTween tw; tw.follow = false; tw.bezier = false; tw.dur = sdDur; tw.target = sdTarget; tw.ease = 1; tw.easeRate = 2.0f;
                pst.fire(tw, sdStart); pst.cur = sdCur;
                const double D = (double)sdDur * kTicksPerSecond, span = (double)sdTarget - (double)sdStart;
                double e = std::fabs(span) < 1e-6 ? 1.0 : ((double)sdCur - (double)sdStart) / span; e = e < 0 ? 0 : (e > 1 ? 1 : e);
                const double u = e < 0.5 ? std::sqrt(e / 2.0) : 1.0 - std::sqrt(2.0 * (1.0 - e)) / 2.0;
                pst.k = (long long)std::llround(u * D);
                pTarget = sdTarget; pH = sdH; src = 1;
            }
        }

        const float centrePrev = camY + 160.0f / zoomPrev - offYPrev;

        if (yt.yev) { restOn = false; src = 2; st1914Known = !anchorTick && yt.tw == 1.0f && camDy > -1e29f; st1914Start = centrePrev; st1914Tan = camDy * kTicksPerSecondF; }
        else if (!anchorTick && src == 2 && !yt.staticY) { src = 0; exitSnap = true; restOn = false; }
        if (anchorTick && src == 2 && restPt > -1e29f && !yt.st.follow) restOn = true;

        if (ev && ev->valid) {
            if (ev->t != in.t) { ++evStampMiss; }
            else {
                ++evUsed;
                if (ev->leave) { if (src == 1) src = 0; }
                else if (src != 2) {
                    gdcam::CamYPortalIn pi; pi.mode = portalModeId(ev->mode); pi.prevRealMode = pi.mode; pi.dual = ev->dual; pi.otherMode = 6;
                    pi.freeMode = ev->freeMode; pi.limitedBefore = (src == 1); pi.portalY = ev->y; pi.noSnap = false;
                    const gdcam::CamYPortalOut po = gdcam::camYPortal(pi);
                    if (po.enter) {
                        gdcam::CamYTween tw; tw.follow = false; tw.bezier = false; tw.dur = po.dur; tw.target = po.target; tw.ease = 1; tw.easeRate = 2.0f;
                        pst.fire(tw, centrePrev);
                        pTarget = po.target; pH = po.h; pDual = ev->dual; src = 1;
                    } else if (src == 1) src = 0;
                }
            }
            ev->valid = false;
        }
        gdcam::CamYIn ci;
        ci.y = (float)in.y; ci.pointY = (float)in.y;
        ci.upsideDown = in.flip && in.frame == 0; ci.rotated = in.frame != 0;
        const bool f1 = in.mode == 1 || in.mode == 3 || in.mode == 4 || in.mode == 7;
        ci.flierNo9c3_9c6 = !f1; ci.flier = f1 || in.mode == 2 || in.mode == 6;
        ci.zoom = yt.zoom; ci.zoomPrev = zoomPrev; ci.offY = yt.offY; ci.offYPrev = offYPrev;
        ci.tw = yt.tw; ci.k2cc = 0.5f; ci.rate2d0 = 10.0f;
        ci.xgate = true; ci.defY = 0.0f; ci.top37a8 = maxPlayY;
        ci.edgeT = yt.edgeTGrp; ci.edgeB = yt.edgeBGrp;
        if (yt.edgeTGrp > 0 || yt.edgeBGrp > 0 || yt.unkCam) unk = true;
        ci.prevCand = prevCand;
        bool snap = first || exitSnap;

        if (!first && src == 0 && in.frame == 0 && std::fabs(in.y - lastY) > 20.0) {
            const double cy = camY, py = in.y; if (320.0 + cy + 90.0 < py || cy - 90.0 > py) snap = true;
        }
        ci.snap = snap;
        float rate = 1.0f;
        if (src == 1) {
            ci.staticOn = true; ci.staticY = pst.step(0.0f, &rate); ci.staticStart = pst.start; ci.staticTarget = pTarget; ci.mode2ec = pH; ci.b310 = true; ci.staticRate = 1.0f;
        } else if (src == 2) {
            ci.staticOn = true;
            if (restOn && yt.tw == 1.0f && !yt.unkCam) {
                ci.staticY = restPt; ci.staticStart = restPt; ci.staticTarget = restPt; ci.staticRate = 1.0f;
            } else if (st1914Known && yt.st.tgtKnown && yt.tw == 1.0f && !yt.unkCam) {
                gdcam::CamYTween tw; tw.follow = yt.st.follow; tw.bezier = yt.st.bez; tw.dur = yt.st.dur; tw.speed = yt.st.speed; tw.tangent = st1914Tan; tw.bz = yt.st.bz; tw.target = yt.st.tgtY; tw.ease = yt.st.ease; tw.easeRate = yt.st.easeRate;
                float r = 1.0f;
                ci.staticY = gdcam::camYStaticPointAt(tw, st1914Start, yt.k, yt.st.tgtY, &r); ci.staticStart = st1914Start; ci.staticTarget = yt.st.tgtY; ci.staticRate = r;
            } else {
                unk = true; ci.staticY = centrePrev; ci.staticStart = centrePrev; ci.staticTarget = centrePrev; ci.staticRate = 1.0f;
            }
        }
        CamyState_ cst; cst.camY = camY;
        float cand = 0.0f;
        const float out = gdcam::camYStep(cst, ci, &cand);
        camDy = first ? -1e30f : out - camY; camY = out; prevCand = cand; zoomPrev = yt.zoom; offYPrev = yt.offY; lastY = in.y; first = false; exitSnap = false;
        ++srcTicks[src]; if (unk) ++unkTicks;
        CamyOut o; o.camY = out; o.zoom = yt.zoom; o.offY = yt.offY; o.src = src; o.unk = unk;
        return o;
    }
private:
    using CamyState_ = gdcam::CamYState;
};

}
