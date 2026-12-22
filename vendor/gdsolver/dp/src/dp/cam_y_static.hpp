
#pragma once
#include "dp/tickrate.hpp"
#include <algorithm>
#include <cmath>
#include "dp/trigshadow.hpp"

namespace dp::gdcam {

struct CamYTween {
    bool follow = false, bezier = false;
    float dur = 0.0f;
    float speed = 1.0f;
    float tangent = 0.0f;
    float bz = 0.0f;
    float target = 0.0f;
    int ease = 0; float easeRate = 2.0f;
};

struct CamYStatic {
    bool on = false;
    CamYTween tw;
    long long k = 0;
    float tprev = 0.0f, start = 0.0f, cur = 0.0f;
    void fire(const CamYTween& t, float startPoint) { tw = t; k = 0; tprev = 0.0f; start = startPoint; cur = startPoint; on = true; }

    float step(float liveY, float* rate) {
        ++k;
        const double D = (double)tw.dur * kTicksPerSecond;
        const float t = D <= 0.0 ? 1.0f : gdtrig::eased((float)std::min(1.0, (double)k / D), tw.ease, tw.easeRate);
        const float T = tw.follow ? liveY : tw.target;
        float nw;
        if (t >= 1.0f) nw = T;
        else if (tw.bezier) {
            const float u = 1.0f - t, p0 = start;
            const float p1 = tw.dur * tw.tangent / 3.0f + p0;
            const float p2 = (p1 - T) * tw.bz + T;
            nw = p1 * 3.0f * t * u * u + u * p0 * u * u + p2 * 3.0f * t * t * u + t * T * t * t;
        } else if (tw.follow) {
            nw = t != tprev ? (T - cur) / ((1.0f - tprev) / (t - tprev)) + cur : cur;
            tprev = t;
        } else nw = start + (T - start) * t;
        cur = nw;
        float r = 1.0f;
        if (tw.follow && t * tw.speed >= 1.0f) r = tw.speed * t;
        if (rate) *rate = r;
        return nw;
    }
};

inline float camYStaticPointAt(const CamYTween& tw, float start, long long k, float T, float* rate) {
    const double D = (double)tw.dur * kTicksPerSecond;
    const float t = D <= 0.0 ? 1.0f : gdtrig::eased((float)std::min(1.0, (double)k / D), tw.ease, tw.easeRate);
    float nw;
    if (t >= 1.0f) nw = T;
    else if (tw.bezier) {
        const float u = 1.0f - t, p0 = start;
        const float p1 = tw.dur * tw.tangent / 3.0f + p0;
        const float p2 = (p1 - T) * tw.bz + T;
        nw = p1 * 3.0f * t * u * u + u * p0 * u * u + p2 * 3.0f * t * t * u + t * T * t * t;
    } else nw = start + (T - start) * t;
    if (rate) *rate = (tw.follow && t * tw.speed >= 1.0f) ? tw.speed * t : 1.0f;
    return nw;
}

}
