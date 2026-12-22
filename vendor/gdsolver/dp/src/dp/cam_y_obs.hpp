
#pragma once
#include <atomic>
#include <cstdlib>
#include <cstdio>
#include <string>
#include "dp/cam_model.hpp"

namespace dp {

inline bool g_camy = false;
inline double g_camyZoomSeed = -1.0, g_camyOffSeed = 0.0;
inline double g_camyRest = -1e30;
inline bool g_camyBand = false;

inline double g_camyStart = -1e30;
inline std::string g_camyStaticSeed;
inline std::string g_camyLevel;

struct CamyPortalEv {
    bool valid = false, leave = false, dual = false, freeMode = false;
    long long t = 0;
    int mode = 0;
    float y = 0.0f;
};
inline thread_local CamyPortalEv g_camyEv;

struct CamyObs {

    std::atomic<long long> portalEnter{0};
    std::atomic<long long> portalLeave{0};
    std::atomic<long long> shPortalOld{0};
    std::atomic<long long> shPortalNew{0};
    std::atomic<long long> shEnter{0}, shLeave{0};

    std::atomic<long long> kidSteps{0}, noTick{0}, stampMiss{0}, tickOk{0}, tick1914{0}, evUsed{0}, evStale{0};
    std::atomic<long long> stepped{0}, unkTicks{0};

    std::atomic<long long> mxGroups{0}, mxKeys{0}, mxMixed{0}, mxMixed05{0}, mxKids{0}, mxKids05{0};

    std::atomic<long long> staticTicks{0}, staticTgtUnk{0}, bandWrites{0}, bandWritesB{0}, anchorExits{0}, trigRewrites{0};
    std::atomic<long long> stChildren{0}, stKeys{0}, stMixed005{0}, stMixed025{0}, stMixed1{0}; std::atomic<int> stMaxMilli{0};
    std::atomic<int> mxMaxSpreadMilli{0};
    std::atomic<bool> printed{false};
    void reset() { for (auto& w : dp::gdcam::g_camLiveWhy) w = 0; staticTicks = 0; staticTgtUnk = 0; bandWrites = 0; bandWritesB = 0; anchorExits = 0; trigRewrites = 0; dp::gdcam::g_camLiveAsked = 0; dp::gdcam::g_camLiveGot = 0; stChildren = 0; stKeys = 0; stMixed005 = 0; stMixed025 = 0; stMixed1 = 0; stMaxMilli = 0; mxGroups = 0; mxKeys = 0; mxMixed = 0; mxMixed05 = 0; mxKids = 0; mxKids05 = 0; mxMaxSpreadMilli = 0; portalEnter = 0; portalLeave = 0; shPortalOld = 0; shPortalNew = 0; shEnter = 0; shLeave = 0; kidSteps = 0; noTick = 0; stampMiss = 0; tickOk = 0; tick1914 = 0; evUsed = 0; evStale = 0; stepped = 0; unkTicks = 0; printed = false; }
};
inline CamyObs g_camyObs;

struct CamYGroup {
    bool valid = false;
    long long t = -1;
    uint64_t key = 0;
    gdcam::CamYTick tick;
    float zoomPrev = 1.0f, offYPrev = 0.0f;
};

inline std::string camySummary() {
    char b[256];
    std::snprintf(b, sizeof b, "static_ticks=%lld tgt_unknown=%lld live_asked=%lld live_answered=%lld band_writes=%lld band_writes_b=%lld why_nocov=%lld why_nomember=%lld why_blind=%lld", g_camyObs.staticTicks.load(), g_camyObs.staticTgtUnk.load(), dp::gdcam::g_camLiveAsked.load(), dp::gdcam::g_camLiveGot.load(), g_camyObs.bandWrites.load(), g_camyObs.bandWritesB.load(), dp::gdcam::g_camLiveWhy[2].load(), dp::gdcam::g_camLiveWhy[3].load(), dp::gdcam::g_camLiveWhy[4].load());
    return b;
}

inline void camyPrint() {
    if (!g_camy) return;
    g_camyObs.printed = true;
    if (g_camyObs.kidSteps.load() > 0)
        std::printf("camy: search children %lld: group input handed %lld, none %lld, stamp mismatches %lld, 1914 static ticks %lld; portal events used %lld, stale %lld; camera stepped %lld, with an input not self-derived %lld\n", g_camyObs.kidSteps.load(), g_camyObs.tickOk.load(), g_camyObs.noTick.load(), g_camyObs.stampMiss.load(), g_camyObs.tick1914.load(), g_camyObs.evUsed.load(), g_camyObs.evStale.load(), g_camyObs.stepped.load(), g_camyObs.unkTicks.load());
    if (g_camyObs.mxGroups.load() > 0)
        std::printf("camy: dedupe keys over %lld groups (children before the dedupe, camY seeded only): keys %lld, mixed (camY spread > 1e-3) %lld, mixed > 0.5 %lld; children in mixed keys %lld, in mixed > 0.5 keys %lld; largest spread %.3f\n", g_camyObs.mxGroups.load(), g_camyObs.mxKeys.load(), g_camyObs.mxMixed.load(), g_camyObs.mxMixed05.load(), g_camyObs.mxKids.load(), g_camyObs.mxKids05.load(), g_camyObs.mxMaxSpreadMilli.load() / 1000.0);
    if (g_camyObs.stChildren.load() > 0)
        std::printf("camy: moving static targets read live from the shadow: asked %lld, answered %lld\n", dp::gdcam::g_camLiveAsked.load(), dp::gdcam::g_camLiveGot.load());
        std::printf("camy: static-1914 children before the dedupe %lld: keys with 2+ of them %lld, band lower edge spread > 0.05 px %lld, > 0.25 px %lld, > 1 px (the key's rounding) %lld; largest spread %.3f\n", g_camyObs.stChildren.load(), g_camyObs.stKeys.load(), g_camyObs.stMixed005.load(), g_camyObs.stMixed025.load(), g_camyObs.stMixed1.load(), g_camyObs.stMaxMilli.load() / 1000.0);
    if (g_camyBand) std::printf("camy: --camyband branch A writes %lld, branch B (offY) writes %lld, anchor exits %lld, zoom / Free Mode trigger rewrites %lld\n", g_camyObs.bandWrites.load(), g_camyObs.bandWritesB.load(), g_camyObs.anchorExits.load(), g_camyObs.trigRewrites.load());
    std::printf("camy: portal enters %lld, leaves %lld (step.hpp); shadow portal ticks: with the old tick %lld, without %lld (enters %lld, leaves %lld) (observation only: camPortal / camTwStart set, nothing read)\n", g_camyObs.portalEnter.load(), g_camyObs.portalLeave.load(), g_camyObs.shPortalOld.load(), g_camyObs.shPortalNew.load(), g_camyObs.shEnter.load(), g_camyObs.shLeave.load());
}

struct CamyAtExit { CamyAtExit() { std::atexit([] { if (g_camy && !g_camyObs.printed) camyPrint(); }); } };
inline CamyAtExit g_camyAtExit;

}
