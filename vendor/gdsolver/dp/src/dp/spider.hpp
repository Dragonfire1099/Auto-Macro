
#pragma once
#include "dp/collide.hpp"
#include "dp/shadow_lite.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace dp {
namespace gdcol {
namespace spider {

inline const std::vector<GObj>*& worldOverride() { static thread_local const std::vector<GObj>* w = nullptr; return w; }
struct Rect { float x, y, w, h; };
inline float minX(const Rect& r) { return r.x; }
inline float maxX(const Rect& r) { return r.x + r.w; }
inline float minY(const Rect& r) { return r.y; }
inline float maxY(const Rect& r) { return r.y + r.h; }
inline Rect objRect(const GObj& o) { return Rect{o.rx, o.ry, o.rw, o.rh}; }

inline bool meets(const Rect& a, const Rect& b) {
    return b.x <= maxX(a) && a.x <= maxX(b) && b.y <= maxY(a) && a.y <= maxY(b);
}

template <class T, class Cmp> inline void crtShortsort(T* lo, T* hi, Cmp& cmp) {
    while (hi > lo) {
        T* mx = lo;
        for (T* p = lo + 1; p <= hi; ++p) if (cmp(*p, *mx) > 0) mx = p;
        std::swap(*mx, *hi);
        --hi;
    }
}
template <class T, class Cmp> inline void crtQsort(T* lo, T* hi, Cmp& cmp) {
    for (;;) {
        const long size = (long)(hi - lo) + 1;
        if (size <= 8) { crtShortsort(lo, hi, cmp); return; }
        T* mid = lo + size / 2;
        if (cmp(*lo, *mid) > 0) std::swap(*lo, *mid);
        if (cmp(*lo, *hi) > 0) std::swap(*lo, *hi);
        if (cmp(*mid, *hi) > 0) std::swap(*mid, *hi);
        T* loguy = lo; T* higuy = hi;
        for (;;) {
            if (mid > loguy) { do { ++loguy; } while (loguy < mid && cmp(*loguy, *mid) <= 0); }
            if (mid <= loguy) { do { ++loguy; } while (loguy <= hi && cmp(*loguy, *mid) <= 0); }
            do { --higuy; } while (higuy > mid && cmp(*higuy, *mid) > 0);
            if (higuy < loguy) break;
            std::swap(*loguy, *higuy);
            if (mid == higuy) mid = loguy;
        }
        ++higuy;
        if (mid < higuy) { do { --higuy; } while (higuy > mid && cmp(*higuy, *mid) == 0); }
        if (mid >= higuy) { do { --higuy; } while (higuy > lo && cmp(*higuy, *mid) == 0); }
        if (higuy - lo >= hi - loguy) {
            if (lo < higuy) crtQsort(lo, higuy, cmp);
            if (loguy < hi) { lo = loguy; continue; }
        } else {
            if (loguy < hi) crtQsort(loguy, hi, cmp);
            if (lo < higuy) { hi = higuy; continue; }
        }
        return;
    }
}

inline int cmpMinY(const GObj* a, const GObj* b) { return (int)(minY(objRect(*a)) * 10.0f) - (int)(minY(objRect(*b)) * 10.0f); }
inline int cmpMaxY(const GObj* a, const GObj* b) { return -(int)(maxY(objRect(*b)) * -10.0f) - (int)(maxY(objRect(*a)) * 10.0f); }
inline int cmpMinX(const GObj* a, const GObj* b) { return (int)(minX(objRect(*a)) * 10.0f) - (int)(minX(objRect(*b)) * 10.0f); }
inline int cmpMaxX(const GObj* a, const GObj* b) { return -(int)(maxX(objRect(*b)) * -10.0f) - (int)(maxX(objRect(*a)) * 10.0f); }

struct Grid {
    static constexpr float kCol = 64.0f;
    static constexpr int kMaxCols = 160, kMaxSpan = 48;

    struct Ent { uint32_t i; uint32_t cls; float y0, y1; };
    const std::vector<GObj>* world = nullptr;
    size_t n = 0;
    bool ok = false;
    int base = 0;
    std::vector<std::vector<Ent>> cols;
    std::vector<Ent> wide;
    std::vector<uint32_t> movers;
    mutable std::vector<uint32_t> stamp, cand;
    mutable uint32_t gen = 0;

    struct MEnt { uint32_t i; float x0, x1, y0, y1; };
    const uint64_t* liveGen = nullptr;
    mutable uint64_t mvGen = 0;
    mutable bool mvOk = false;
    mutable std::vector<MEnt> mv[2];
};
inline const Grid*& gridPtr() { static thread_local const Grid* p = nullptr; return p; }
inline bool gridRelevant(const GObj& o) { return !o.spiderUiDetached && (o.type == 0 || o.type == 0x19 || o.type == 0x15 || o.type == 2 || o.type == 0x2f); }
inline uint32_t gridClass(const GObj& o) { return (o.type == 2 || o.type == 0x2f) ? 2u : 1u; }
inline float hazardRadius(const GObj& o) {
    if (o.scaleX == 1.0f && o.scaleY == 1.0f) return o.radius;

    return (o.scaleX > o.scaleY ? o.scaleX : o.scaleY) * o.radius;
}

inline void gridReach(const GObj& o, float& x0, float& x1, float& y0, float& y1) {
    if ((o.type == 2 || o.type == 0x2f) && o.radius > 0.0f) {
        const float R = std::max(o.radius, hazardRadius(o));
        const float x = (float)o.realX(), y = (float)o.realY();
        x0 = x - R; x1 = x + R; y0 = y - R; y1 = y + R;
    } else {
        x0 = o.rx; x1 = o.rx + o.rw; if (x1 < x0) std::swap(x0, x1);
        y0 = o.ry; y1 = o.ry + o.rh; if (y1 < y0) std::swap(y0, y1);
    }
}
inline int gridColOf(float x) { return (int)std::floor(x / Grid::kCol); }
inline void gridBuild(Grid& g, const std::vector<GObj>& W, const std::vector<char>& isMover) {
    g = Grid();
    g.world = &W; g.n = W.size();
    int lo = 0, hi = -1;
    bool any = false;
    struct Span { Grid::Ent e; int a, b; };
    std::vector<Span> spans;
    for (size_t i = 0; i < W.size(); ++i) {
        const GObj& o = W[i];
        if (!gridRelevant(o)) continue;
        if (isMover[i]) { g.movers.push_back((uint32_t)i); continue; }
        float x0, x1, y0, y1;
        gridReach(o, x0, x1, y0, y1);
        Grid::Ent e{(uint32_t)i, gridClass(o), y0, y1};
        if (!(y0 > -1e30f && y1 < 1e30f)) { e.y0 = -3.0e38f; e.y1 = 3.0e38f; }
        if (!(x0 > -1e6f && x1 < 1e7f)) { g.wide.push_back(e); continue; }
        const int a = gridColOf(x0 - 1.0f), b = gridColOf(x1 + 1.0f);
        if (b - a > Grid::kMaxSpan) { g.wide.push_back(e); continue; }
        spans.push_back(Span{e, a, b});
        if (!any) { lo = a; hi = b; any = true; } else { lo = std::min(lo, a); hi = std::max(hi, b); }
    }
    g.base = lo;
    g.cols.assign(any ? (size_t)(hi - lo + 1) : 0, std::vector<Grid::Ent>());
    for (const Span& s : spans) for (int c = s.a; c <= s.b; ++c) g.cols[(size_t)(c - lo)].push_back(s.e);
    g.stamp.assign(W.size(), 0u);
    g.ok = true;
}

inline bool gridCandidates(const Grid& g, const std::vector<GObj>& W, float x0, float x1, float y0, float y1, uint32_t mask, std::vector<uint32_t>& out) {
    if (x1 < x0) std::swap(x0, x1);
    if (y1 < y0) std::swap(y0, y1);
    if (!(x0 > -1e6f && x1 < 1e7f) || !(y0 > -1e30f && y1 < 1e30f)) return false;
    const int a = gridColOf(x0 - 1.0f), b = gridColOf(x1 + 1.0f);
    if (b - a >= Grid::kMaxCols) return false;
    const float ylo = y0 - 1.0f, yhi = y1 + 1.0f;
    out.clear();
    if (++g.gen == 0) { std::fill(g.stamp.begin(), g.stamp.end(), 0u); g.gen = 1; }
    auto take = [&](const Grid::Ent& e) {
        if ((e.cls & mask) == 0 || e.y1 < ylo || e.y0 > yhi || g.stamp[e.i] == g.gen) return;
        g.stamp[e.i] = g.gen; out.push_back(e.i);
    };
    for (int c = std::max(a, g.base); c <= b && c - g.base < (int)g.cols.size(); ++c)
        for (const Grid::Ent& e : g.cols[(size_t)(c - g.base)]) take(e);
    for (const Grid::Ent& e : g.wide) take(e);
    if (g.liveGen) {
        if (!g.mvOk || g.mvGen != *g.liveGen) {
            g.mv[0].clear(); g.mv[1].clear();
            for (uint32_t i : g.movers) {
                const GObj& o = W[i];
                Grid::MEnt e{i, 0.0f, 0.0f, 0.0f, 0.0f};
                gridReach(o, e.x0, e.x1, e.y0, e.y1);
                if (!(e.x1 == e.x1 && e.x0 == e.x0 && e.y1 == e.y1 && e.y0 == e.y0)) { e.x0 = e.y0 = -3.0e38f; e.x1 = e.y1 = 3.0e38f; }
                g.mv[gridClass(o) == 2u ? 1 : 0].push_back(e);
            }
            g.mvGen = *g.liveGen; g.mvOk = true;
        }
        for (int k = 0; k < 2; ++k) {
            if ((mask & (k ? 2u : 1u)) == 0) continue;
            for (const Grid::MEnt& e : g.mv[k]) {
                if (e.x1 < x0 - 1.0f || e.x0 > x1 + 1.0f || e.y1 < ylo || e.y0 > yhi) continue;
                out.push_back(e.i);
            }
        }
    } else for (uint32_t i : g.movers) {
        const GObj& o = W[i];
        float ox0, ox1, oy0, oy1;
        gridReach(o, ox0, ox1, oy0, oy1);
        if ((gridClass(o) & mask) == 0) continue;
        if (ox1 < x0 - 1.0f || ox0 > x1 + 1.0f || oy1 < ylo || oy0 > yhi) {
            if (ox1 == ox1 && ox0 == ox0 && oy1 == oy1 && oy0 == oy0) continue;
        }
        out.push_back(i);
    }
    std::sort(out.begin(), out.end());
    return true;
}inline const Grid* gridFor(const std::vector<GObj>* src) {
    const Grid* g = gridPtr();
    return (g && g->ok && g->world == src && g->n == src->size()) ? g : nullptr;
}

struct Sections {
    float sx, sy;
    int x0, x1, y0, y1;

    static float queryCoord(float v, float s) { return v > 0.0f ? std::min(v, 1e7f) * s : 0.0f; }
    static int objectCell(double v, float s) {
        if (!(v > 0.0)) return 0;
        return (int)(v < 1e7 ? v * (double)s : (double)(1e7f * s));
    }
    Sections(const Layer& l, const Rect& r)
        : sx(l.scaleX > 0.0f ? l.scaleX : 0.01f), sy(l.scaleY > 0.0f ? l.scaleY : (l.dynHeight ? 0.01f : 0.0f)),
          x0((int)std::max(0.0f, queryCoord(minX(r), sx) - 1.0f)), x1((int)(queryCoord(maxX(r), sx) + 1.0f)),
          y0((int)std::max(0.0f, queryCoord(minY(r), sy) - 1.0f)), y1((int)(queryCoord(maxY(r), sy) + 1.0f)) {}

    std::pair<int, int> cell(const GObj& o) const {

        if (o.spiderSecX >= -1 && o.spiderSecY >= -1 && !o.extCol) return {o.spiderSecX, o.spiderSecY};
        return {objectCell(o.realX(), sx), objectCell(o.realY(), sy)};
    }
    bool contains(const GObj& o) const {
        const auto [x, y] = cell(o);
        return x >= x0 && x <= x1 && y >= y0 && y <= y1;
    }
};

inline bool staticHit(const GObj& o, const Rect& r, const Sections& sections) {

    if (o.spiderUiDetached || (o.inactive && !o.farHold)) return false;
    if (!(o.type == 0 || o.type == 0x19 || o.type == 0x15)) return false;
    if (g_spiderNoExtCol && o.extCol) return false;
    return meets(r, objRect(o)) && sections.contains(o);
}

inline float ccpDist(float ax, float ay, float bx, float by) { const float dx = ax - bx, dy = ay - by; return std::sqrt(dx * dx + dy * dy); }

inline bool hazardHit(const GObj& o, const Rect& r, const Sections& sections) {
    if (o.spiderUiDetached || (o.inactive && !o.farHold)) return false;
    if (!(o.type == 2 || o.type == 0x2f)) return false;
    if (g_spiderNoExtCol && o.extCol) return false;
    if (!sections.contains(o)) return false;
    if (!(o.radius > 0.0f)) {
        if (!meets(r, objRect(o))) return false;

        bool outerOb = o.spiderOuterOb != 0;
        if (o.spiderOuterOb < 0) {

            const int angle = o.rot >= -0x1p31f && o.rot < 0x1p31f ? (int)o.rot : INT32_MIN;
            outerOb = o.radius <= 0.0f && angle % 90 != 0;
        }
        if (outerOb) {
            const Obb rb = makeObb(r.x + r.w * 0.5f, r.y + r.h * 0.5f, r.w, r.h, 0.0f);
            if (!obbOverlap(objObb(o), rb)) return false;
        }
        return true;
    }
    const float R = hazardRadius(o);

    const float cx = (float)o.realX(), cy = (float)o.realY();
    const float x1 = maxX(r), x0 = minX(r), y1 = maxY(r), y0 = minY(r);
    const bool inside = cx >= x0 && cx <= x1 && cy >= y0 && cy <= y1;
    bool add = inside;
    if (!add) {

        add = R > std::fabs(ccpDist(x1, y1, cx, cy)) || R > std::fabs(ccpDist(x1, y0, cx, cy))
              || R > std::fabs(ccpDist(x0, y0, cx, cy)) || R > std::fabs(ccpDist(x0, y1, cx, cy));
        if (!add) {
            float qx = cx, qy = cy;
            if (x1 < qx) qx = x1;
            if (qx < x0) qx = x0;
            if (qy < y0) qy = y0;
            if (y1 < qy) qy = y1;
            add = R > ccpDist(qx, qy, cx, cy);
        }
    }
    return add;
}

template <class Hit>
inline std::vector<const GObj*> inRect(const std::vector<GObj>& src, const Layer& layer, const Rect& r, uint32_t mask, Hit hit) {
    const Sections sections(layer, r);
    std::vector<const GObj*> v;
    bool indexed = false;
    if (const Grid* g = gridFor(&src)) {
        if (gridCandidates(*g, src, r.x, r.x + r.w, r.y, r.y + r.h, mask, g->cand)) {
            indexed = true;
            for (uint32_t i : g->cand) if (hit(src[i], r, sections)) v.push_back(&src[i]);
            static const bool check = std::getenv("SPIDERGRID_CHECK") != nullptr;
            if (check) {
                std::vector<const GObj*> ref;
                for (const GObj& o : src) if (hit(o, r, sections)) ref.push_back(&o);
                if (ref != v) { std::fprintf(stderr, "SPIDERGRID_CHECK: the index answered %zu objects, the scan %zu, for the strip x %.3f w %.3f\n", v.size(), ref.size(), r.x, r.w); std::abort(); }
            }
        }
    }
    if (!indexed) for (const GObj& o : src) if (hit(o, r, sections)) v.push_back(&o);

    const auto bySection = [&](const GObj* a, const GObj* b) {
        const auto ac = sections.cell(*a), bc = sections.cell(*b);
        if (ac != bc) return ac < bc;
        const int as = a->spiderFixedSlot, bs = b->spiderFixedSlot;
        if (as >= 0 || bs >= 0) return as >= 0 && (bs < 0 || as < bs);
        return (uint32_t)a->uid < (uint32_t)b->uid;
    };
    if (!std::is_sorted(v.begin(), v.end(), bySection)) std::stable_sort(v.begin(), v.end(), bySection);
    return v;
}

inline std::vector<const GObj*> staticInRect(Ctx& c, const Rect& r) {
    const std::vector<GObj>* src = worldOverride() ? worldOverride() : c.objs;
    if (!src) return std::vector<const GObj*>();
    return inRect(*src, c.L, r, 1u, staticHit);
}

inline std::vector<const GObj*> hazardsInRect(Ctx& c, const Rect& r) {
    const std::vector<GObj>* src = worldOverride() ? worldOverride() : c.objs;
    if (!src) return std::vector<const GObj*>();
    return inRect(*src, c.L, r, 2u, hazardHit);
}

inline bool internal(Ctx& c, bool again);
inline int& callCount() { static thread_local int n = 0; return n; }
inline bool& debugOn() { static bool d = false; return d; }

struct LastQuery { std::vector<int> staticUids, hazardUids; bool widened = false; };
inline LastQuery& lastQuery() { static thread_local LastQuery q; return q; }

inline bool slopeLanding(const GObj& o, float px, float py, float half, bool sideways, bool upside, float& landing) {
    const float ox = (float)o.realX(), oy = (float)o.realY();
    const float axis = sideways ? ox : oy;
    auto sample = [&](const GObj& slope, float logicalY) {
        if (slopeIsTop(slope.slopeDir) == upside) return false;

        const float dy = (float)(slopeYPos(slope, px) - (double)logicalY);
        landing = (axis + dy) - (upside ? -half : half);
        return true;
    };
    if (!sideways) return sample(o, oy);

    GObj turned = o;
    const float sn = std::sin(1.5707964f), cs = std::cos(1.5707964f);
    const float dx = ox - px, dy = oy - py;
    const float nx = (float)((double)(cs * dx - sn * dy) + px);
    const float ny = (float)((double)(cs * dy + sn * dx) + py);

    const float logicalX = o.spiderSlopeLockX ? ox : (float)(o.realX() + (double)(nx - ox));
    const float logicalY = (float)(o.realY() + (double)(ny - oy));
    if (o.spiderSlopeCachedOffset && o.spiderOuterOb == 0) {

        const auto sideAngle = [](float a) { return std::fabs(a) == 90.0f || std::fabs(a) == 270.0f; };
        turned.rot -= 90.0f;
        if (sideAngle(o.rot) != sideAngle(turned.rot)) std::swap(turned.rw, turned.rh);
        turned.rx = (logicalX + o.spiderSlopeBoxDx) - turned.rw * 0.5f;
        turned.ry = (logicalY + o.spiderSlopeBoxDy) - turned.rh * 0.5f;
        determineSlopeDirection(turned);
    } else {
        turnObjectAboutPlayer(turned, px, py);

        if (o.spiderSlopeLockX) turned.rx += logicalX - nx;
    }
    return sample(turned, logicalY);
}

inline bool internal(Ctx& c, bool again) {
    Mem& P = c.P;
    if (P.u8(0x9c8) || P.u8(0xa32) || P.u8(0x7e9)) return false;
    const bool sideways = P.u8(po::Sideways) != 0;
    const bool upside = P.u8(po::Upside) != 0;
    const bool leftward = P.u8(po::Leftward) != 0;
    const bool plat = P.u8(po::Platformer) != 0;
    float scale8 = P.f32(0x9f8);
    scale8 = scale8 * 8.0f;
    const bool freeLike = sideways || c.L.freeMode ||
        !(P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing) || P.u8(po::ModeBall) || P.u8(po::ModeSpider));

    refreshRect(P);
    const Rect R0{P.f32(0x358), P.f32(0x35c), P.f32(0x360), P.f32(0x364)};
    Rect A = R0;
    const float posX = P.f32(po::PosX), posY = P.f32(po::PosY);
    float lo, hi;
    if (!sideways) {
        if (!freeLike) { lo = c.L.minPortalY; hi = c.L.maxPortalY; }
        else {
            const float t = posY - 3000.0f;
            lo = (90.0f < t) ? t : 90.0f;
            hi = posY + 3000.0f;
        }
    } else {
        hi = posX + 3000.0f;
        const float t = posX - 3000.0f;
        lo = (0.0f < t) ? t : 0.0f;
    }
    Rect B, C;
    if (!upside) {
        if (sideways) {
            A.x = A.x + (A.w - 2.0f);
            A.w = hi - A.x;
        } else {
            A.y = A.y + (A.h - 2.0f);
            A.h = hi - A.y;
        }
    } else {
        if (sideways) {
            const float d = A.x - lo;
            A.x = lo;
            A.w = d + 2.0f;
        } else {
            const float d = A.y - lo;
            A.y = lo;
            A.h = d + 2.0f;
        }
    }
    if (sideways) {
        B = A;
        B.h = R0.h; B.y = R0.y;
        C = B;
        C.h = C.h + 4.0f;
        B.y = B.y + (A.h - scale8) * 0.5f;
        B.h = scale8;
    } else {
        B = A;
        B.w = R0.w; B.x = R0.x;
        C = B;
        C.w = C.w + 4.0f;
        B.x = B.x + (A.w - scale8) * 0.5f;
        B.w = scale8;
    }
    if (!plat) {
        if (!sideways) A.w = R0.w * 0.5f + 1.0f; else A.h = R0.h * 0.5f + 1.0f;
        if (!leftward) {
            if (!sideways) A.x = R0.w * 0.5f + R0.x; else A.y = R0.h * 0.5f + R0.y;
        } else {
            if (!sideways) A.x = (R0.x - R0.w * 0.5f) - 1.0f; else A.y = (R0.y - R0.h * 0.5f) - 1.0f;
        }
    } else {
        if (!sideways) { A.x = A.x + 1.0f; A.w = A.w + -2.0f; }
        else { A.h = A.h + -2.0f; A.y = A.y + 1.0f; }
    }
    std::vector<const GObj*> stat = staticInRect(c, A);
    std::vector<const GObj*> haz = hazardsInRect(c, B);
    int (*cmp)(const GObj*, const GObj*);
    if (!sideways) cmp = upside ? cmpMaxY : cmpMinY;
    else cmp = upside ? cmpMaxX : cmpMinX;
    bool widened = again;
    if ((stat.empty() && !haz.empty()) || again) {
        widened = true;
        stat = staticInRect(c, C);
    }
    auto cmpf = [&](const GObj* a, const GObj* b) { return cmp(a, b); };
    if (!stat.empty()) crtQsort(stat.data(), stat.data() + stat.size() - 1, cmpf);
    if (!haz.empty()) crtQsort(haz.data(), haz.data() + haz.size() - 1, cmpf);

    {
        LastQuery& q = lastQuery();
        q.staticUids.clear(); q.hazardUids.clear();
        for (const GObj* o : stat) q.staticUids.push_back(o->uid);
        for (const GObj* o : haz) q.hazardUids.push_back(o->uid);
        q.widened = widened;
    }
    if (debugOn()) {
        std::printf("  spider: pos (%.4f %.4f) R0 (%.4f %.4f %.4f %.4f) band lo %.4f hi %.4f upside %d sideways %d widened %d\n", posX, posY, R0.x, R0.y, R0.w, R0.h, lo, hi, upside, sideways, widened);
        std::printf("  A (%.4f %.4f %.4f %.4f) B (%.4f %.4f %.4f %.4f) C (%.4f %.4f %.4f %.4f)\n", A.x, A.y, A.w, A.h, B.x, B.y, B.w, B.h, C.x, C.y, C.w, C.h);
        for (const GObj* o : stat) std::printf("  static uid %d type %d rect (%.4f %.4f %.4f %.4f)\n", o->uid, o->type, o->rx, o->ry, o->rw, o->rh);
        for (const GObj* o : haz) std::printf("  hazard uid %d type %d rect (%.4f %.4f %.4f %.4f) radius %.2f\n", o->uid, o->type, o->rx, o->ry, o->rw, o->rh, o->radius);
    }
    float f24 = 0.0f, f23 = 0.0f;
    bool sil = false;

    auto coordOf = [&](const GObj& o) { return (float)(sideways ? o.realX() : o.realY()); };
    if (stat.empty()) {
        if (!haz.empty()) { sil = true; f23 = coordOf(*haz[0]); }
    } else {
        const int n = (int)stat.size();
        const float dimHalf = (sideways ? R0.w : R0.h) * 0.5f;
        const float posCoord = sideways ? posX : posY;
        for (int i = 0; i < n; ++i) {
            const GObj& o = *stat[(size_t)i];
            const Rect orc = objRect(o);
            if (!upside) f23 = (sideways ? minX(orc) : minY(orc)) - dimHalf;
            else f23 = dimHalf + (sideways ? maxX(orc) : maxY(orc));
            sil = o.type == 0x19 && slopeLanding(o, posX, posY, dimHalf, sideways, upside, f23);

            const bool reachable = upside ? f23 <= posCoord + 10.0f : f23 >= posCoord - 10.0f;
            bool check = false, endLoop = false;
            if (!reachable) { f23 = 0.0f; continue; }
            if (plat) {
                if (!sil) endLoop = true; else check = true;
            } else if (!leftward) {
                const float v = sideways ? minY(orc) : minX(orc);
                const float ref = sideways ? posY : posX;
                if (v > ref) check = true; else endLoop = true;
            } else {
                const float v = sideways ? maxY(orc) : maxX(orc);
                const float ref = sideways ? posY : posX;
                if (ref > v) check = true; else endLoop = true;
            }
            if (endLoop) break;
            (void)check;
            bool hit = false;
            for (int j = 0; j < n; ++j) {
                if (j == i) continue;
                Rect T = R0;
                if (!sideways) T.y = f23 - R0.h * 0.5f; else T.x = f23 - R0.w * 0.5f;
                Rect rj = objRect(*stat[(size_t)j]);
                if (!sil) {
                    if (!sideways) { rj.h = rj.h + -4.0f; rj.y = rj.y + 2.0f; }
                    else { rj.w = rj.w + -4.0f; rj.x = rj.x + 2.0f; }
                }
                if (meets(rj, T)) { hit = true; break; }
            }
            if (!hit) break;
            if (sil) {
                if (f24 == 0.0f) f24 = f23;
                else if (!upside) { if (f24 > f23) f24 = f23; }
                else { if (f23 > f24) f24 = f23; }
            }
            f23 = 0.0f;
        }
        sil = false;
    }
    if (!plat) f24 = 0.0f;
    else if (f24 != 0.0f) {
        if (!upside) { if (f23 > f24) f23 = f24; }
        else { if (f24 > f23) f23 = f24; }
    }
    if (f23 == 0.0f) {
        if (f24 != 0.0f) f23 = f24;
        else if (!upside) f23 = hi - (sideways ? R0.w : R0.h) * 0.5f;
        else f23 = (sideways ? R0.w : R0.h) * 0.5f + lo;
    }
    if (!sil && !haz.empty()) {
        const float h = coordOf(*haz[0]);
        const bool proceed = !upside ? (f23 > h) : (h > f23);
        if (proceed) {
            if (!widened) return internal(c, true);
            f23 = h;
        }
    }
    ++callCount();
    float nx = P.f32(po::PosX), ny = P.f32(po::PosY);
    if (sideways) nx = f23; else ny = f23;
    setPosition(P, nx, ny);
    P.u8(0x369, 1);
    playerFlipGravity(c, upside ? 0 : 1, true);
    setYVelocity(P, P.u8(po::Upside) ? 1.0 : -1.0);
    P.u8(0x7f0, 0);
    P.u8(0x98d, 0);
    c.topDict.clear();
    c.botDict.clear();
    P.put<int64_t>(0x5e0, -1);
    P.put<int64_t>(0x5d0, -1);
    P.put<int64_t>(0x5d8, -1);
    if (sideways) P.f32(0xa98, nx); else P.f32(0xa9c, ny);
    P.put<uint64_t>(0x828, P.get<uint64_t>(0xaa8));
    if (P.u8(0x7ec) && !P.u8(0x733)) {
        for (size_t k = 0x820; k < 0x826; ++k) P.u8(k, 0xff);
        P.put<uint64_t>(0x810, P.get<uint64_t>(0xaa8));
        P.put<uint32_t>(0x818, 0x3e99999au);
        P.put<uint32_t>(0x81c, 0x3d4ccccdu);
    }
    return true;
}

inline bool spiderTestJump(Ctx& c) {
    Mem& P = c.P;
    const bool did = internal(c, false);

    if (c.gameEvents) c.gameEvents->push_back({gdev::kSpiderTeleport, -1, -1});
    if (!(P.u8(po::ModeShip) || P.u8(po::ModeUfo) || P.u8(po::ModeWave) || P.u8(po::ModeSwing) || P.u8(po::ModeBall) || P.u8(po::ModeSpider))) {
        float a;
        if (P.u8(po::Sideways)) a = P.u8(po::Upside) ? 90.0f : 270.0f;
        else a = P.u8(po::Upside) ? 180.0f : 0.0f;
        if (P.f32(0x38) != a || P.f32(0x3c) != a) {
            P.put<uint16_t>(0x368, 0x101);
            P.u8(0x350, 1);
            P.f32(0x38, a); P.f32(0x3c, a);
            P.u8(0x390, (a == 90.0f || a == -90.0f || a == 270.0f || a == -270.0f) ? 1 : 0);
        }
    }
    return did;
}

}
}
}
