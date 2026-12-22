
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dp::gdcam {

struct CamYIn {

    float y = 0.0f;
    float pointY = 0.0f;
    bool upsideDown = false;
    bool rotated = false;
    bool flier = false;
    bool flierNo9c3_9c6 = true;

    float zoom = 1.0f, zoomPrev = 1.0f;
    float offY = 0.0f, offYPrev = 0.0f;
    float offApplied = 0.0f, offAppliedPrev = 0.0f;
    float tw = 1.0f;
    float k2cc = 0.0f, rate2d0 = 0.0f;
    bool snap = false;
    bool staticOn = false;
    float staticY = 0.0f;
    float staticStart = 0.0f, staticTarget = 0.0f, mode2ec = 0.0f; bool b310 = false;
    float staticRate = 1.0f;
    float rotTween = 0.0f;

    int edgeT = 0, edgeB = 0; bool xgate = false;
    float edgeTy = -99999.0f, edgeBy = -99999.0f;
    float defY = 0.0f, top37a8 = 0.0f;

    float post500Prev = 0.0f;
    float prevCand = 0.0f;
};

struct CamYState { float camY = 0.0f; };

namespace camy_detail {
inline float clampY(float v, float ymin, float ymax) {
    if (0.0f < ymax && ymax < v) v = ymax;
    if (v < ymin) v = ymin;
    return v;
}
}

inline float camYStep(const CamYState& s, const CamYIn& in, float* candOut = nullptr) {
    using namespace camy_detail;
    const float H = 320.0f;
    float cam = s.camY - in.offAppliedPrev;
    cam = cam + (in.offY - in.offYPrev);
    const float z = in.zoom, zp = in.zoomPrev, P = in.y, off = in.offY;
    const float Hz = H / z, half = Hz * 0.5f;

    const bool b5 = !in.staticOn && !in.rotated && !in.upsideDown && in.pointY == 105.0f && zp <= z && z != zp && in.flierNo9c3_9c6 && P <= Hz - 90.0f / z;
    if (z != zp && !b5) cam = cam + (H / zp * 0.5f - H / z * 0.5f);
    float cand, rate;
    if (!in.staticOn && b5) { cand = off + 0.0f; rate = 1.0f; }
    else if (in.staticOn) {
        float v = in.staticY;
        if (in.b310) {
            const float tg = in.staticTarget, mn = (in.mode2ec * 0.5f) / z + 90.0f;
            if (tg < mn) {
                const float pg = tg == in.staticStart ? 0.0f : (tg - v) / (tg - in.staticStart);
                v = (mn - tg) * (1.0f - pg) + v;
            }
        }
        cand = v - half + off;
        rate = in.staticRate > 1.0f ? in.staticRate : 1.0f;
    } else if (in.rotated) {
        cand = (P - half) + in.rotTween + off;
        rate = 1.0f;
    } else {
        float top, bot;
        if (in.flier) {
            const float m = (160.0f - ((158.0f - 30.0f) * in.k2cc + 30.0f)) / z;
            top = bot = m; rate = in.rate2d0;
        } else {
            top = 70.0f; bot = 40.0f; rate = 10.0f;
            if (in.upsideDown) std::swap(top, bot);
        }
        if (off + P <= cam + half + top) {
            if (off + P < cam + half - bot) cand = (P - half) + bot + off; else cand = cam;
        } else cand = (P - half) - top + off;
    }
    if (!b5) {
        if (in.snap) rate = 1.0f;
        else if (in.post500Prev > 0.0f) rate = 30.0f;
    } else rate = 10.0f;

    const float defy = in.defY;
    float ymax, ymin;
    if (in.edgeT > 0) { float ty = in.edgeTy; if (ty == -99999.0f) ty = defy; ymax = ty - Hz; }
    else ymax = in.top37a8 - 150.0f - Hz;
    if (in.edgeB > 0) { float by = in.edgeBy; if (by == -99999.0f) by = defy; ymin = by >= 0.0f ? by : 0.0f; }
    else ymin = defy >= 0.0f ? defy : 0.0f;
    const float dt = 0.25f * std::min(in.tw, 1.0f);
    const bool staticY = in.staticOn;
    const float pc = in.prevCand;
    if (!b5) {
        if (in.xgate) {
            if (cand > ymax) cand = ymax;
            if (in.edgeT > 0 && !(cand <= ymax - 60.0f)) {
                const bool skip = cand < pc && cand < cam;
                if (!skip && !(24.0f <= rate) && !(rate == 1.0f && staticY)) rate = (1.0f - (ymax - cand) / 60.0f) * (24.0f - rate) + rate;
            }
        }
        if (ymin > cand) cand = ymin;
        if (in.edgeB > 0 && !(ymin + 60.0f <= cand)) {
            const bool skip = pc < cand && cam < cand;
            if (!skip && !(24.0f <= rate) && !(rate == 1.0f && staticY)) rate = (1.0f - (cand - ymin) / 60.0f) * (24.0f - rate) + rate;
        }
    }
    if (candOut) *candOut = cand;
    cand = clampY(cand, ymin, ymax);
    float out;
    if (rate > 1.0f) { const float d = dt > 0.0f ? rate / dt : rate; out = (cand - cam) / d + cam; }
    else out = cand;
    out = clampY(out, ymin, ymax);
    return clampY(out + in.offApplied, ymin, ymax);
}

}
