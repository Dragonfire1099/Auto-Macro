#pragma once
#include "dp/bands.hpp"

namespace dp {

constexpr int kEnvTwinUidBase = 100000000;

struct Obj {
    double cx, cy, hw, hh;
    uint8_t type;

    int id = 0;

    int uid = -1;

    double radius = 0.0;

    uint8_t oneway = 0;

    int8_t gpBit = -1;

    uint8_t dynObj = 0;

    uint8_t recStatic = 0;

    uint8_t rotTurned = 0;

    uint8_t extCol = 0;

    uint8_t slope = 0;
    uint8_t slopeHazard = 0;

    uint8_t slopeDir = 0;
    double sy0 = 0.0, sy1 = 0.0;

    double rot = 0.0;

    uint8_t oriented = 0;
    double ohw = 0, ohh = 0;
    double rc = 1, rs = 0;

    uint8_t obbOk = 0;
    float gc[8] = {0,0,0,0,0,0,0,0};
    uint8_t hasGc = 0;
    double gcx = 0, gcy = 0;
    double bhw = 0, bhh = 0;
    double bc = 1, bs = 0;

    double dcy = 0.0;

    float pcy = __builtin_nanf("");

    double dcx = 0.0;

    double dhh = 0.0;

    double tpY = 0.0;
    uint8_t tpGrav = 0;

    uint8_t tpKeep = 0;

    TpForce tpForce;

    double tpEx = 0.0, tpEy = 0.0;

    uint8_t tpSave = 0;
    double tpXOff = 0.0, tpRY = 0.0;

    double tpRX = 0.0;
    uint8_t tpSaveIgx = 0;

    uint8_t flipY = 0;

    uint8_t flipX = 0;

    uint8_t freeMode = 0;

    uint8_t rev = 0;

    uint8_t multiAct = 0;

    uint8_t spentRun = 0;

    int16_t pendBox = -1;
    uint8_t pendOff = 0;

    float holdTapX = 0.f;
    uint8_t recOn = 1;

    uint8_t onPrev = 1;
    uint8_t onNew = 0;

    float sclX = 1.f, sclY = 1.f;

    float sclPX = 1.f, sclPY = 1.f;
    long long sclT = -1;

    double rotSup = 0.0;
    long long rotT = -1;

    float uhw = 0.0f, uhh = 0.0f;

    double ayBx = 0.0, ayBy = 0.0, ayCx = 0.0;
    long long ayT = -1;
    int ayArea = 0;
    const void* ayDef = nullptr;
};

inline bool objFacingDown(const Obj& o) {
    const int r = (int)o.rot;
    const bool f = (o.flipY != 0);
    if (r % 90 == 0) return (std::abs(r) == 180) ? !f : f;
    const bool in = (r >= 91 && r <= 269) || (r >= -269 && r <= -91);
    return f ? !in : in;
}

#pragma fp_contract(off)
struct ObbF32P { float x, y; };
struct ObbF32Box { ObbF32P c[4]; ObbF32P ax[2]; double org[2]; };

inline ObbF32Box obbF32FromCorners(const ObbF32P* c) {
    ObbF32Box b;
    for (int k = 0; k < 4; ++k) b.c[k] = c[k];
    const ObbF32P e[2] = { ObbF32P{b.c[1].x - b.c[0].x, b.c[1].y - b.c[0].y},
                           ObbF32P{b.c[3].x - b.c[0].x, b.c[3].y - b.c[0].y} };
    for (int i = 0; i < 2; ++i) {
        const float ls = e[i].x * e[i].x + e[i].y * e[i].y;
        const float r = 1.0f / ls;
        b.ax[i] = ObbF32P{e[i].x * r, e[i].y * r};
        b.org[i] = (double)(b.c[0].y * b.ax[i].y + b.c[0].x * b.ax[i].x);
    }
    return b;
}
inline ObbF32Box obbF32Build(double cx, double cy, double hw, double hh, double ang) {
    const float fa = (float)ang;
    const float sn = sinf(fa), cs = cosf(fa);
    const float fhw = (float)hw, fhh = (float)hh;
    const ObbF32P X{cs * fhw, sn * fhw}, Y{-sn * fhh, cs * fhh};
    const ObbF32P C{(float)cx, (float)cy};
    const ObbF32P cmx{C.x - X.x, C.y - X.y}, cpx{C.x + X.x, C.y + X.y};
    const ObbF32P c[4] = { ObbF32P{cmx.x - Y.x, cmx.y - Y.y}, ObbF32P{cpx.x - Y.x, cpx.y - Y.y},
                           ObbF32P{cpx.x + Y.x, cpx.y + Y.y}, ObbF32P{cmx.x + Y.x, cmx.y + Y.y} };
    return obbF32FromCorners(c);
}
inline bool obbF32OneWay(const ObbF32Box& a, const ObbF32Box& o) {
    for (int i = 0; i < 2; ++i) {
        double lo = 0.0, hi = 0.0;
        for (int k = 0; k < 4; ++k) {
            const double p = (double)(a.ax[i].x * o.c[k].x + a.ax[i].y * o.c[k].y);
            if (k == 0 || p < lo) lo = p;
            if (k == 0 || p > hi) hi = p;
        }
        if (a.org[i] + 1.0 < lo || hi < a.org[i]) return false;
    }
    return true;
}
inline bool obbSatF32(double cx1, double cy1, double hw1, double hh1, double a1,
                      double cx2, double cy2, double hw2, double hh2, double a2) {
    const ObbF32Box A = obbF32Build(cx1, cy1, hw1, hh1, a1), B = obbF32Build(cx2, cy2, hw2, hh2, a2);
    return obbF32OneWay(A, B) && obbF32OneWay(B, A);
}

inline bool obbHitGcF32(const float* gc, double px, double py, double half, double ang) {
    const ObbF32P c[4] = { ObbF32P{gc[0], gc[1]}, ObbF32P{gc[2], gc[3]}, ObbF32P{gc[4], gc[5]}, ObbF32P{gc[6], gc[7]} };
    const ObbF32Box A = obbF32FromCorners(c), B = obbF32Build(px, py, half, half, ang);
    return obbF32OneWay(A, B) && obbF32OneWay(B, A);
}
#pragma fp_contract(on)
inline bool obbSat(double cx1, double cy1, double hw1, double hh1, double a1,
                   double cx2, double cy2, double hw2, double hh2, double a2) {
    return obbSatF32(cx1, cy1, hw1, hh1, a1, cx2, cy2, hw2, hh2, a2);
}

inline bool orientedHit(const Obj& o, double px, double py, double half,
                        double pRot = 0.0) {
    if (!o.oriented)
        return std::fabs(px - o.cx) <= o.hw + half
            && std::fabs(py - o.cy) < o.hh + half;
    if (o.hasGc && std::fabs(o.cx - o.gcx) < 1e-3 && std::fabs(o.cy - o.gcy) < 1e-3)
        return obbHitGcF32(o.gc, px, py, half, -pRot * 3.14159265358979 / 180.0);

    const double thO = std::atan2(-o.rs, o.rc);
    return obbSat(o.cx, o.cy, o.ohw, o.ohh, -thO,
                  px, py, half, half,
                  -pRot * 3.14159265358979 / 180.0);
}

constexpr double kSawMargin = 0.05;
inline double sawMarginFor(uint8_t mode) {
    if (mode == 5) return 0.10;
    if (mode == 2 || mode == 1) return 0.0;
    if (mode == 4) return 0.0;
    if (mode == 3) return 0.0;
    if (mode == 0) return 0.0;
    return kSawMargin;
}

inline bool obbOverlap(const Obj& o, double px, double py, double ph,
                       double pdeg) {
    const double th = -pdeg * (1.0 / kRadToDeg);
    if (o.hasGc && std::fabs(o.cx - o.gcx) < 1e-3 && std::fabs(o.cy - o.gcy) < 1e-3)
        return obbHitGcF32(o.gc, px, py, ph, th);

    return obbSatF32(o.cx, o.cy, o.bhw, o.bhh, std::atan2(o.bs, o.bc), px, py, ph, ph, th);
}

inline double sawRectHalfB(int mode, int mini) {
    if (mode < 0) return -1.0;
    const double s = mini ? 0.6 : 1.0;
    if (mode == 4) return 5.0 * s;
    if (mode == 6) return 13.5 * s;
    return 15.0 * s;
}

inline std::vector<std::pair<double, double>> g_holdTapSpans;
inline bool nearHoldTap(double x) {
    for (const auto& sp : g_holdTapSpans)
        if (x >= sp.first - 30.0 && x <= sp.second + 15.0) return true;
    return false;
}

inline bool hazardHit(const Obj* o, double px, double py, double half,
                      double margin, double sawAdd = kSawMargin,
                      int mode = -1, int mini = 0) {
    if (o->radius > 0.0) {
        const double dx = px - o->cx, dy = py - o->cy;
        const double hRect = sawRectHalfB(mode, mini);

        if (hRect >= 0.0 && !g_fixRadiusCollision) {

            const double r = o->radius + margin + sawMarginFor((uint8_t)mode);
            const double ex = std::fabs(dx) - hRect, ey = std::fabs(dy) - hRect;
            if (ex < 0.0 && ey < 0.0) return true;
            return ex * ex + ey * ey < r * r;
        }

        const double hA = hRect >= 0.0 ? hRect : half;
        const double r = hA + o->radius + margin
                       + (hRect >= 0.0 ? kSawMargin : sawAdd);
        return dx * dx + dy * dy < r * r;
    }

    if (o->obbOk) {
        const double dx = px - o->cx, dy = py - o->cy;
        const double h = half + margin;

        const double r = h * (std::fabs(o->bc) + std::fabs(o->bs));
        const double lx = dx * o->bc + dy * o->bs;
        const double ly = -dx * o->bs + dy * o->bc;
        if (std::fabs(lx) >= o->bhw + r || std::fabs(ly) >= o->bhh + r)
            return false;

        const double ex = o->bhw * std::fabs(o->bc) + o->bhh * std::fabs(o->bs);
        const double ey = o->bhw * std::fabs(o->bs) + o->bhh * std::fabs(o->bc);
        return std::fabs(dx) < ex + h && std::fabs(dy) < ey + h;
    }

    return std::fabs(px - o->cx) <= o->hw + half + margin
        && std::fabs(py - o->cy) <= o->hh + half + margin;
}

}
