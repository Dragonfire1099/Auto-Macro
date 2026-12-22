#pragma once

#include "mod/tickrate.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace p1 {
namespace panelgeom {

constexpr float kPi = 3.14159265358979f;

struct Color { float r = 0.f, g = 0.f, b = 0.f, a = 0.f; };
inline Color hex(unsigned v, float a = 1.f) {
    return Color{((v >> 16) & 255u) / 255.f, ((v >> 8) & 255u) / 255.f, (v & 255u) / 255.f, a};
}
inline Color withAlpha(Color c, float a) { c.a = a; return c; }

inline float num(std::string_view f, float d = 0.f) {
    char b[48];
    const size_t n = std::min(f.size(), sizeof(b) - 1);
    std::memcpy(b, f.data(), n);
    b[n] = 0;
    char* end = nullptr;
    const float v = std::strtof(b, &end);
    return end == b ? d : v;
}
inline long long inum(std::string_view f, long long d = 0) {
    char b[32];
    const size_t n = std::min(f.size(), sizeof(b) - 1);
    std::memcpy(b, f.data(), n);
    b[n] = 0;
    char* end = nullptr;
    const long long v = std::strtoll(b, &end, 10);
    if (end == b) {
        const float x = num(f, (float)d);
        return (long long)x;
    }
    return v;
}

template <class F>
inline void forEachLine(std::string_view text, F&& fn) {
    size_t p = 0;
    while (p < text.size()) {
        size_t q = text.find('\n', p);
        if (q == std::string_view::npos) q = text.size();
        size_t e = q;
        if (e > p && text[e - 1] == '\r') --e;
        fn(text.substr(p, e - p));
        p = q + 1;
    }
}

struct Cells {
    static constexpr int kMax = 96;
    std::string_view c[kMax];
    int n = 0;
    void split(std::string_view line) {
        n = 0;
        size_t p = 0;
        while (n < kMax) {
            const size_t q = line.find(',', p);
            if (q == std::string_view::npos) { c[n++] = line.substr(p); break; }
            c[n++] = line.substr(p, q - p);
            p = q + 1;
        }
    }
    std::string_view at(int i) const { return (i >= 0 && i < n) ? c[i] : std::string_view(); }
};

struct Obj {
    int id = 0, type = 0, uid = -1;
    float cx = 0.f, cy = 0.f, w = 30.f, h = 30.f, radius = 0.f, rot = 0.f, sy0 = 0.f, sy1 = 0.f;
    int sdir = 0;
    float nw = -1.f, nh = -1.f;
    bool grouped = false;
};

inline bool isTurned(float rot) {
    const float m = std::fmod(std::fmod(rot, 90.f) + 90.f, 90.f);
    return m > 0.01f && m < 89.99f;
}

inline void setNominal(Obj& o, const float* obb) {
    if (obb) { o.nw = obb[0]; o.nh = obb[1]; return; }
    if (!isTurned(o.rot)) {
        const long long q = std::llround(o.rot / 90.f);
        const bool odd = (q % 2) != 0;
        o.nw = odd ? o.h : o.w;
        o.nh = odd ? o.w : o.h;
        return;
    }
    const float a = o.rot * kPi / 180.f, c = std::fabs(std::cos(a)), s = std::fabs(std::sin(a));
    const float det = c * c - s * s;
    if (std::fabs(det) > 0.2f) {
        o.nw = (o.w * c - o.h * s) / det;
        o.nh = (o.h * c - o.w * s) / det;
    }
}

inline bool hiddenType(int t) { return t == 7 || t == 20; }

using ObbMap = std::unordered_map<int, std::pair<float, float>>;
inline ObbMap parseObb(std::string_view text) {
    ObbMap out;
    int cUid = -1, cOob = -1, cX[6] = {-1, -1, -1, -1, -1, -1};
    bool first = true;
    Cells cs;
    forEachLine(text, [&](std::string_view line) {
        cs.split(line);
        if (first) {
            first = false;
            for (int i = 0; i < cs.n; ++i) {
                const std::string_view h = cs.c[i];
                if (h == "uid") cUid = i;
                else if (h == "oob") cOob = i;
                else if (h == "x0") cX[0] = i;
                else if (h == "y0") cX[1] = i;
                else if (h == "x1") cX[2] = i;
                else if (h == "y1") cX[3] = i;
                else if (h == "x2") cX[4] = i;
                else if (h == "y2") cX[5] = i;
            }
            return;
        }
        if (cUid < 0 || cOob < 0 || cX[5] < 0 || cs.n <= std::max(cOob, cX[5])) return;
        if (cs.c[cOob] != "1") return;
        float c[6];
        for (int k = 0; k < 6; ++k) c[k] = num(cs.c[cX[k]]);
        out[(int)inum(cs.c[cUid], -1)] = {std::hypot(c[2] - c[0], c[3] - c[1]), std::hypot(c[4] - c[2], c[5] - c[3])};
    });
    return out;
}

struct Level {
    std::vector<Obj> objs;
    std::unordered_map<int, int> byUid;
    static constexpr float kBucket = 240.f;
    long long gx0 = 0;
    std::vector<std::vector<int>> cells;
    std::vector<int> wide;
    float minX = 0.f, maxX = 0.f;
    size_t hidden = 0;

    void index() {
        byUid.clear();
        cells.clear();
        wide.clear();
        if (objs.empty()) return;
        minX = objs[0].cx; maxX = objs[0].cx;
        for (const Obj& o : objs) {
            minX = std::min(minX, o.cx - o.w / 2);
            maxX = std::max(maxX, o.cx + o.w / 2);
        }
        gx0 = (long long)std::floor(minX / kBucket);
        const long long g1 = (long long)std::floor(maxX / kBucket);
        cells.assign((size_t)(g1 - gx0 + 1), {});
        for (int i = 0; i < (int)objs.size(); ++i) {
            const Obj& o = objs[(size_t)i];
            if (o.uid >= 0) byUid[o.uid] = i;
            const long long a = (long long)std::floor((o.cx - o.w / 2) / kBucket);
            const long long b = (long long)std::floor((o.cx + o.w / 2) / kBucket);
            if (b - a > 40) { wide.push_back(i); continue; }
            for (long long g = a; g <= b; ++g) cells[(size_t)(g - gx0)].push_back(i);
        }
    }

    mutable std::vector<unsigned> stamp;
    mutable unsigned curStamp = 0;
    template <class F>
    void query(float x0, float x1, F&& fn) const {
        if (objs.empty()) return;
        if (stamp.size() != objs.size()) stamp.assign(objs.size(), 0u);
        if (++curStamp == 0) { std::fill(stamp.begin(), stamp.end(), 0u); curStamp = 1; }
        const long long a = std::max<long long>(gx0, (long long)std::floor(x0 / kBucket));
        const long long b = std::min<long long>(gx0 + (long long)cells.size() - 1, (long long)std::floor(x1 / kBucket));
        for (long long g = a; g <= b; ++g)
            for (int i : cells[(size_t)(g - gx0)])
                if (stamp[(size_t)i] != curStamp) { stamp[(size_t)i] = curStamp; fn(i); }
        for (int i : wide) {
            const Obj& o = objs[(size_t)i];
            if (o.cx + o.w / 2 < x0 || o.cx - o.w / 2 > x1) continue;
            if (stamp[(size_t)i] != curStamp) { stamp[(size_t)i] = curStamp; fn(i); }
        }
    }
};

inline Level parseObjrects(std::string_view text, const ObbMap* obb) {
    Level L;
    int cId = -1, cType = -1, cCx = -1, cCy = -1, cW = -1, cH = -1, cGr = -1, cUid = -1, cRad = -1, cRot = -1,
        cSy0 = -1, cSy1 = -1, cSdir = -1;
    bool first = true;
    Cells cs;
    forEachLine(text, [&](std::string_view line) {
        cs.split(line);
        if (first) {
            first = false;
            for (int i = 0; i < cs.n; ++i) {
                const std::string_view h = cs.c[i];
                if (h == "id") cId = i;
                else if (h == "type") cType = i;
                else if (h == "cx") cCx = i;
                else if (h == "cy") cCy = i;
                else if (h == "w") cW = i;
                else if (h == "h") cH = i;
                else if (h == "groups") cGr = i;
                else if (h == "uid") cUid = i;
                else if (h == "radius") cRad = i;
                else if (h == "rot") cRot = i;
                else if (h == "sy0") cSy0 = i;
                else if (h == "sy1") cSy1 = i;
                else if (h == "sdir") cSdir = i;
            }
            return;
        }
        if (cType < 0 || cCx < 0 || cCy < 0 || cUid < 0 || cs.n <= cUid) return;
        Obj o;
        o.type = (int)inum(cs.at(cType), -1);
        if (hiddenType(o.type)) { ++L.hidden; return; }
        o.id = (int)inum(cs.at(cId));
        o.cx = num(cs.at(cCx));
        o.cy = num(cs.at(cCy));
        o.w = num(cs.at(cW), 30.f);
        o.h = num(cs.at(cH), 30.f);
        o.uid = (int)inum(cs.at(cUid), -1);
        o.radius = num(cs.at(cRad));
        o.rot = num(cs.at(cRot));
        o.sy0 = num(cs.at(cSy0));
        o.sy1 = num(cs.at(cSy1));
        o.sdir = (int)inum(cs.at(cSdir));
        o.grouped = cGr >= 0 && inum(cs.at(cGr)) > 0;
        float sides[2];
        const float* ob = nullptr;
        if (obb) {
            const auto it = obb->find(o.uid);
            if (it != obb->end()) { sides[0] = it->second.first; sides[1] = it->second.second; ob = sides; }
        }
        setNominal(o, ob);
        L.objs.push_back(o);
    });
    L.index();
    return L;
}

struct MoverRow { int t = 0; float cx = 0.f, cy = 0.f, w = 0.f, h = 0.f, rot = 0.f; unsigned char on = 1; };
struct Mover {
    int obj = -1;
    bool initOn = true;
    std::vector<MoverRow> rows;

    float bx0 = 0.f, bx1 = 0.f, by0 = 0.f, by1 = 0.f;
};
struct Movers {
    std::vector<Mover> m;
    long long cover = -1;
    long long rowsRead = 0;
};

inline Movers parseGroups(std::string_view text, const Level& L, long long tMax) {
    Movers out;
    std::unordered_map<int, size_t> slot;
    std::unordered_map<int, bool> initOn;
    long long last = -1, end = -1;
    Cells cs;
    forEachLine(text, [&](std::string_view line) {
        if (line.empty()) return;
        cs.split(line);
        const std::string_view h = cs.c[0];
        if (h == "init") {
            if (cs.n >= 3) initOn[(int)inum(cs.c[1])] = (cs.c[2] != "0");
            return;
        }
        if (h == "end") {
            if (cs.n >= 2) end = std::max(end, inum(cs.c[1], -1));
            return;
        }
        if (cs.n < 8 || h.empty() || !(std::isdigit((unsigned char)h[0]) || h[0] == '-')) return;
        const long long t = inum(h);
        last = std::max(last, t);
        if (t > tMax) return;
        const int uid = (int)inum(cs.c[1], -1);
        const auto bu = L.byUid.find(uid);
        if (bu == L.byUid.end()) return;
        auto it = slot.find(uid);
        if (it == slot.end()) {
            it = slot.emplace(uid, out.m.size()).first;
            Mover mv;
            mv.obj = bu->second;
            out.m.push_back(std::move(mv));
        }
        MoverRow r;
        r.t = (int)t;
        r.cx = num(cs.c[2]); r.cy = num(cs.c[3]); r.w = num(cs.c[4]); r.h = num(cs.c[5]);
        r.on = (unsigned char)(inum(cs.c[6]) != 0);
        r.rot = num(cs.c[7]);
        out.m[it->second].rows.push_back(r);
        ++out.rowsRead;
    });
    for (Mover& mv : out.m) {
        const int uid = L.objs[(size_t)mv.obj].uid;
        const auto io = initOn.find(uid);
        mv.initOn = (io == initOn.end()) ? true : io->second;
        std::stable_sort(mv.rows.begin(), mv.rows.end(),
                         [](const MoverRow& a, const MoverRow& b) { return a.t < b.t; });
        const Obj& o = L.objs[(size_t)mv.obj];
        auto grow = [&](bool first, float cx, float cy, float w, float h) {
            const float hd = 0.71f * std::max(w, h) + 1.f;
            if (first) { mv.bx0 = cx - hd; mv.bx1 = cx + hd; mv.by0 = cy - hd; mv.by1 = cy + hd; return; }
            mv.bx0 = std::min(mv.bx0, cx - hd); mv.bx1 = std::max(mv.bx1, cx + hd);
            mv.by0 = std::min(mv.by0, cy - hd); mv.by1 = std::max(mv.by1, cy + hd);
        };
        grow(true, o.cx, o.cy, o.w, o.h);
        for (const MoverRow& r : mv.rows) grow(false, r.cx, r.cy, r.w, r.h);
    }
    out.cover = std::max(last, end);
    return out;
}

struct Pose { float cx = 0.f, cy = 0.f, w = 0.f, h = 0.f, rot = 0.f; bool on = true; };

inline Pose staticPose(const Obj& o) { return Pose{o.cx, o.cy, o.w, o.h, o.rot, true}; }

inline Pose moverPose(const Obj& o, const Mover& m, long long t) {
    const auto& r = m.rows;
    size_t lo = 0, hi = r.size();
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (r[mid].t <= t) lo = mid + 1; else hi = mid;
    }
    if (lo == 0) return Pose{o.cx, o.cy, o.w, o.h, o.rot, m.initOn};
    const MoverRow& q = r[lo - 1];
    return Pose{q.cx, q.cy, q.w, q.h, q.rot, q.on != 0};
}

struct Frame {
    float x = 0.f, y = 0.f, vy = 0.f;
    float x2 = 0.f, y2 = 0.f;
    signed char mode = 0;
    signed char flip = 0, mini = 0, dual = 0, og = 0;
    signed char gframe = 0;
    bool valid = false;
    bool model = false;
};

struct Track {
    std::vector<Frame> f;
    long long first = -1, last = -1;
    long long serial = -2;
    long long modelFrom = -1;
    void finish() {
        first = last = -1;
        for (size_t i = 0; i < f.size(); ++i)
            if (f[i].valid) { if (first < 0) first = (long long)i; last = (long long)i; }
    }
    bool has(long long t) const { return t >= 0 && (size_t)t < f.size() && f[(size_t)t].valid; }
    const Frame* at(long long t) const { return has(t) ? &f[(size_t)t] : nullptr; }

    bool nearest(long long t, Frame& out, bool& gap) const {
        gap = false;
        if (has(t)) { out = f[(size_t)t]; return true; }
        if (first < 0) return false;
        long long p = std::min<long long>(t, last), n = std::max<long long>(t, first);
        while (p >= first && !has(p)) --p;
        while (n <= last && !has(n)) ++n;
        const bool hp = p >= first && has(p), hn = n <= last && has(n);
        if (!hp && !hn) return false;
        gap = true;
        if (hp && hn) {
            const float w = (float)(t - p) / (float)std::max<long long>(1, n - p);
            out = f[(size_t)p];
            out.x = f[(size_t)p].x + (f[(size_t)n].x - f[(size_t)p].x) * w;
            out.y = f[(size_t)p].y + (f[(size_t)n].y - f[(size_t)p].y) * w;
            out.model = f[(size_t)n].model && w > 0.5f;
        } else out = f[(size_t)(hp ? p : n)];
        return true;
    }
};

inline Track parseModelTrace(std::string_view text) {
    Track tr;
    const size_t nl = text.rfind('\n');
    if (nl == std::string_view::npos) return tr;
    text = text.substr(0, nl + 1);
    int cT = -1, cX = -1, cY = -1, cVy = -1, cMode = -1, cGr = -1, cDual = -1, cY2 = -1, cFlip = -1, cFrame = -1, cDead = -1;
    bool head = true, dead = false;
    Cells cs;
    forEachLine(text, [&](std::string_view line) {
        if (line.empty() || dead) return;
        cs.split(line);
        if (head) {
            head = false;
            for (int i = 0; i < cs.n; ++i) {
                const std::string_view h = cs.c[i];
                if (h == "tick") cT = i; else if (h == "x") cX = i; else if (h == "y") cY = i;
                else if (h == "vy") cVy = i; else if (h == "mode") cMode = i; else if (h == "grounded") cGr = i;
                else if (h == "dual") cDual = i; else if (h == "y2") cY2 = i; else if (h == "flip") cFlip = i;
                else if (h == "frame") cFrame = i; else if (h == "dead") cDead = i;
            }
            return;
        }
        const int need = std::max({cT, cX, cY, cVy, cMode, cGr, cDual, cY2, cFlip, cFrame, cDead});
        if (cT < 0 || cX < 0 || cY < 0 || cs.n <= need) return;
        const long long t = inum(cs.c[cT], -1);
        if (t < 0 || t > 4000000) return;
        if ((size_t)t >= tr.f.size()) tr.f.resize((size_t)t + 1);
        Frame& f = tr.f[(size_t)t];
        f.x = num(cs.c[cX]); f.y = num(cs.c[cY]);
        f.vy = cVy >= 0 ? num(cs.c[cVy]) : 0.f;
        f.x2 = f.x;
        f.y2 = cY2 >= 0 ? num(cs.c[cY2]) : 0.f;
        f.mode = cMode >= 0 ? (signed char)inum(cs.c[cMode]) : (signed char)0;
        f.dual = cDual >= 0 ? (signed char)(inum(cs.c[cDual]) != 0) : (signed char)0;
        f.flip = cFlip >= 0 ? (signed char)(inum(cs.c[cFlip]) != 0) : (signed char)0;
        f.og = cGr >= 0 ? (signed char)(inum(cs.c[cGr]) != 0) : (signed char)0;
        f.gframe = cFrame >= 0 ? (signed char)(inum(cs.c[cFrame]) & 3) : (signed char)0;
        f.valid = true;
        f.model = true;
        if (cDead >= 0 && inum(cs.c[cDead]) != 0) dead = true;
    });
    tr.finish();
    tr.modelFrom = tr.first;
    return tr;
}

struct Ghost {
    long long t0 = 0;
    std::vector<Frame> f;
    long long first() const { return t0; }
    long long last() const { return t0 + (long long)f.size() - 1; }
    const Frame* at(long long t) const {
        if (t < t0 || t > last()) return nullptr;
        const Frame& r = f[(size_t)(t - t0)];
        return r.valid ? &r : nullptr;
    }
    float endX() const { return f.empty() ? 0.f : f.back().x; }
};
inline std::shared_ptr<const Ghost> ghostOf(const Track& model) {
    auto g = std::make_shared<Ghost>();
    if (model.first < 0) return g;
    g->t0 = model.first;
    g->f.assign(model.f.begin() + model.first, model.f.begin() + model.last + 1);
    return g;
}

inline Track spliceGhost(const Track* gd, const Ghost& g) {
    Track out;
    if (g.f.empty()) {
        if (gd) out = *gd;
        return out;
    }
    out.f.resize((size_t)g.last() + 1);
    if (gd) {
        const size_t n = std::min(gd->f.size(), (size_t)g.first());
        for (size_t i = 0; i < n; ++i) out.f[i] = gd->f[i];
    }
    for (long long i = g.first(); i <= g.last(); ++i) out.f[(size_t)i] = g.f[(size_t)(i - g.first())];
    out.modelFrom = g.first();
    out.finish();
    return out;
}
inline Track spliceModel(const Track* gd, const Track& model) {
    if (model.first < 0) return spliceGhost(gd, Ghost{});
    return spliceGhost(gd, *ghostOf(model));
}

inline void stretchOf(const Track& tr, long long span, long long& a, long long& z) {
    z = tr.last;
    a = tr.first;
    if (span > 0 && z - a > span) a = z - span;
}

struct Clock {
    double tick = 0.0;
    double hold = 0.0;
    bool advance(double dt, double speed, long long a, long long z) {
        if (hold > 0.0) {
            hold -= dt;
            if (hold > 0.0) return false;
            hold = 0.0;
            tick = (double)a;
            return true;
        }
        tick += dt * tickrate::kTicksPerSecond * speed;
        if (tick < (double)a) tick = (double)a;
        if (tick >= (double)z) { tick = (double)z; hold = 1.5; }
        return false;
    }
};

struct Mark { long long t = 0; float x = 0.f, y = 0.f; bool kill = false; };

struct Axes { float f[2], l[2]; };
inline const Axes& axesOf(int frame) {
    static const Axes A[4] = {{{1, 0}, {0, 1}}, {{0, -1}, {1, 0}}, {{-1, 0}, {0, 1}}, {{0, 1}, {1, 0}}};
    return A[(frame >= 0 && frame < 4) ? frame : 0];
}

inline float halfOf(int mode, int mini) {
    if (mode == 4) return mini ? 2.f : 5.f;
    if (mode == 6) return mini ? 8.1f : 13.5f;
    return mini ? 9.f : 15.f;
}

struct Box { float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f; };

struct Prim {
    enum Kind : unsigned char { Poly, Seg, Dot };
    Kind kind = Poly;
    int n = 0;
    size_t off = 0;
    Color fill, line;
    float lw = 0.f;
};

struct Scene {
    Box clip;
    std::vector<float> pts;
    std::vector<Prim> prims;
    std::vector<float> tmpA, tmpB;

    void reset(const Box& b) { clip = b; pts.clear(); prims.clear(); }
    bool inside(float x, float y) const { return x >= clip.x0 && x <= clip.x1 && y >= clip.y0 && y <= clip.y1; }

    static void clipEdge(const std::vector<float>& in, std::vector<float>& out, int ax, float edge, float side) {
        out.clear();
        const size_t n = in.size() / 2;
        if (!n) return;
        auto dist = [&](size_t i) { return side * (in[2 * i + (size_t)ax] - edge); };
        for (size_t i = 0; i < n; ++i) {
            const size_t j = (i + 1) % n;
            const float di = dist(i), dj = dist(j);
            const bool ii = di >= 0.f, jj = dj >= 0.f;
            if (ii) { out.push_back(in[2 * i]); out.push_back(in[2 * i + 1]); }
            if (ii != jj) {
                const float k = di / (di - dj);
                out.push_back(in[2 * i] + (in[2 * j] - in[2 * i]) * k);
                out.push_back(in[2 * i + 1] + (in[2 * j + 1] - in[2 * i + 1]) * k);
            }
        }
    }

    bool poly(const float* xy, int n, Color fill, float bw = 0.f, Color border = Color{}) {
        if (n < 3) return false;
        bool allIn = true;
        float mnx = xy[0], mxx = xy[0], mny = xy[1], mxy = xy[1];
        for (int i = 0; i < n; ++i) {
            mnx = std::min(mnx, xy[2 * i]); mxx = std::max(mxx, xy[2 * i]);
            mny = std::min(mny, xy[2 * i + 1]); mxy = std::max(mxy, xy[2 * i + 1]);
            if (!inside(xy[2 * i], xy[2 * i + 1])) allIn = false;
        }
        if (mxx < clip.x0 || mnx > clip.x1 || mxy < clip.y0 || mny > clip.y1) return false;
        Prim p;
        p.kind = Prim::Poly;
        p.fill = fill; p.line = border; p.lw = bw;
        p.off = pts.size();
        if (allIn) {
            pts.insert(pts.end(), xy, xy + 2 * n);
            p.n = n;
        } else {
            tmpA.assign(xy, xy + 2 * n);
            clipEdge(tmpA, tmpB, 0, clip.x0, 1.f);  tmpA.swap(tmpB);
            clipEdge(tmpA, tmpB, 0, clip.x1, -1.f); tmpA.swap(tmpB);
            clipEdge(tmpA, tmpB, 1, clip.y0, 1.f);  tmpA.swap(tmpB);
            clipEdge(tmpA, tmpB, 1, clip.y1, -1.f); tmpA.swap(tmpB);
            if (tmpA.size() < 6) return false;
            pts.insert(pts.end(), tmpA.begin(), tmpA.end());
            p.n = (int)(tmpA.size() / 2);
            p.lw = 0.f;
        }
        prims.push_back(p);
        return true;
    }

    bool rect(float x0, float y0, float x1, float y1, Color fill, float bw = 0.f, Color border = Color{}) {
        const float v[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
        return poly(v, 4, fill, bw, border);
    }

    bool seg(float ax, float ay, float bx, float by, float hw, Color c) {
        float t0 = 0.f, t1 = 1.f;
        const float dx = bx - ax, dy = by - ay;
        const float p[4] = {-dx, dx, -dy, dy};
        const float q[4] = {ax - clip.x0, clip.x1 - ax, ay - clip.y0, clip.y1 - ay};
        for (int i = 0; i < 4; ++i) {
            if (p[i] == 0.f) { if (q[i] < 0.f) return false; continue; }
            const float r = q[i] / p[i];
            if (p[i] < 0.f) { if (r > t1) return false; t0 = std::max(t0, r); }
            else            { if (r < t0) return false; t1 = std::min(t1, r); }
        }
        Prim s;
        s.kind = Prim::Seg; s.n = 2; s.line = c; s.lw = hw; s.off = pts.size();
        pts.push_back(ax + dx * t0); pts.push_back(ay + dy * t0);
        pts.push_back(ax + dx * t1); pts.push_back(ay + dy * t1);
        prims.push_back(s);
        return true;
    }

    bool dot(float x, float y, float r, Color c) {
        if (!inside(x, y)) return false;
        Prim d;
        d.kind = Prim::Dot; d.n = 1; d.line = c; d.lw = r; d.off = pts.size();
        pts.push_back(x); pts.push_back(y);
        prims.push_back(d);
        return true;
    }

    bool circle(float x, float y, float r, Color fill, float bw = 0.f, Color border = Color{}, int sides = 18) {
        float v[2 * 40];
        sides = std::max(6, std::min(sides, 40));
        for (int i = 0; i < sides; ++i) {
            const float a = 2.f * kPi * (float)i / (float)sides;
            v[2 * i] = x + std::cos(a) * r;
            v[2 * i + 1] = y + std::sin(a) * r;
        }
        return poly(v, sides, fill, bw, border);
    }
};

struct View {
    float cx = 0.f, cy = 0.f, scale = 1.f, px = 0.f, py = 0.f;
    float X(float x) const { return px + (x - cx) * scale; }
    float Y(float y) const { return py + (y - cy) * scale; }
    float worldX0(const Box& b) const { return cx + (b.x0 - px) / scale; }
    float worldX1(const Box& b) const { return cx + (b.x1 - px) / scale; }
    float worldY0(const Box& b) const { return cy + (b.y0 - py) / scale; }
    float worldY1(const Box& b) const { return cy + (b.y1 - py) / scale; }
};

namespace pal {
inline Color solid(float a = 1.f) { return hex(0x96a0af, a); }
inline Color hazard(float a = 1.f) { return hex(0xe14646, a); }
inline Color portal(float a = 1.f) { return hex(0x509af5, a); }
inline Color mover(float a = 1.f) { return hex(0x78c882, a); }
inline Color other(float a = 1.f) { return hex(0x777788, a); }
inline Color gd(float a = 1.f) { return hex(0xffffff, a); }
inline Color mark(float a = 1.f) { return hex(0xffa63d, a); }
inline Color killMark(float a = 1.f) { return hex(0xff5b4b, a); }
inline Color model(float a = 1.f) { return hex(0x5ab4ff, a); }
}

inline bool isPortalType(int t) {
    switch (t) {
        case 3: case 4: case 5: case 6: case 14: case 15: case 16: case 17: case 18: case 19: case 23: case 24:
        case 26: case 27: case 28: case 33: case 41: case 42: return true;
        default: return false;
    }
}
inline bool padColor(int t, Color& c) {
    switch (t) {
        case 8: c = hex(0xf2d03b); return true;
        case 9: c = hex(0xee82c8); return true;
        case 10: c = hex(0x3fc9ee); return true;
        case 34: c = hex(0xe8493f); return true;
        case 44: c = hex(0xb07cf0); return true;
        default: return false;
    }
}
inline bool ringColor(int t, Color& c) {
    switch (t) {
        case 11: c = hex(0xf2d03b); return true;
        case 12: c = hex(0xee82c8); return true;
        case 13: c = hex(0x3fc9ee); return true;
        case 29: c = hex(0x5ad06a); return true;
        case 32: c = hex(0x303030); return true;
        case 35: c = hex(0xe8493f); return true;
        case 36: c = hex(0xbbbbbb); return true;
        case 37: case 38: c = hex(0xc88af0); return true;
        case 43: c = hex(0xb07cf0); return true;
        case 46: c = hex(0x5fe0d0); return true;
        default: return false;
    }
}

inline void rotRectCorners(float cx, float cy, float w, float h, float deg, float out[8]) {
    const float a = deg * kPi / 180.f, c = std::cos(a), s = std::sin(a), hw = w / 2, hh = h / 2;
    const float lx[4] = {-1, 1, 1, -1}, ly[4] = {-1, -1, 1, 1};
    for (int i = 0; i < 4; ++i) {

        out[2 * i] = cx + lx[i] * hw * c + ly[i] * hh * s;
        out[2 * i + 1] = cy - lx[i] * hw * s + ly[i] * hh * c;
    }
}

inline void drawObject(Scene& s, const View& v, const Obj& o, const Pose& p, bool isMover) {
    const int t = o.type;
    const float scale = v.scale;
    const float x0 = v.X(p.cx - p.w / 2), x1 = v.X(p.cx + p.w / 2), y0 = v.Y(p.cy - p.h / 2), y1 = v.Y(p.cy + p.h / 2);
    if (x1 < s.clip.x0 || x0 > s.clip.x1 || y1 < s.clip.y0 || y0 > s.clip.y1) return;
    const float thin = 0.35f;
    if (!p.on) {
        const Color c = hex(0x55556a, 0.9f);
        s.seg(x0, y0, x1, y0, thin * 0.5f, c); s.seg(x1, y0, x1, y1, thin * 0.5f, c);
        s.seg(x1, y1, x0, y1, thin * 0.5f, c); s.seg(x0, y1, x0, y0, thin * 0.5f, c);
        return;
    }
    Color col = isMover ? pal::mover() : pal::other();
    Color pc;
    if (!isMover) {
        if (t == 0 || t == 25) col = pal::solid();
        else if (t == 2) col = pal::hazard();
        else if (isPortalType(t)) col = pal::portal();
        else if (padColor(t, pc) || ringColor(t, pc)) col = pc;
    } else if (t == 2) {
        col = pal::hazard();
    }
    if (t == 25) {
        const float yl = v.Y(o.sy0), yr = v.Y(o.sy1);
        if (o.sdir == 0 || o.sdir == 2) {
            const float q[8] = {x0, yl, x1, yr, x1, y0, x0, y0};
            s.poly(q, 4, withAlpha(col, 0.55f));
        } else if (o.sdir == 1 || o.sdir == 3) {
            const float q[8] = {x0, yl, x1, yr, x1, y1, x0, y1};
            s.poly(q, 4, withAlpha(col, 0.55f));
        }
        s.seg(x0, yl, x1, yr, thin, col);
        return;
    }
    Color padc;
    if (padColor(t, padc)) {
        s.rect(x0, y0, x1, std::max(y1, y0 + 1.0f), withAlpha(padc, 0.85f));
        return;
    }
    Color ringc;
    if (ringColor(t, ringc) || (t == 2 && o.radius > 0.f)) {
        const float rad = std::max(1.0f, (o.radius > 0.f ? o.radius : p.w / 2) * scale);
        if (t == 2) s.circle(v.X(p.cx), v.Y(p.cy), rad, withAlpha(col, 0.7f));
        else        s.circle(v.X(p.cx), v.Y(p.cy), rad, Color{}, thin * 1.4f, col);
        return;
    }
    if ((t == 2 || t == 0) && isTurned(p.rot) && o.nw > 0.f && o.nh > 0.f) {
        float q[8];
        rotRectCorners(p.cx, p.cy, o.nw, o.nh, p.rot, q);
        for (int i = 0; i < 4; ++i) { q[2 * i] = v.X(q[2 * i]); q[2 * i + 1] = v.Y(q[2 * i + 1]); }
        s.poly(q, 4, withAlpha(col, t == 0 ? 0.8f : 0.9f));
        return;
    }
    if (t == 2 || t == 0) {
        s.rect(x0, y0, std::max(x1, x0 + 0.6f), std::max(y1, y0 + 0.6f), withAlpha(col, t == 0 ? 0.8f : 0.9f));
        return;
    }
    if (isPortalType(t)) {
        s.rect(x0, y0, x1, y1, withAlpha(col, 0.35f), thin, col);
        return;
    }
    s.rect(v.X(p.cx) - 0.7f, v.Y(p.cy) - 0.7f, v.X(p.cx) + 0.7f, v.Y(p.cy) + 0.7f, col);
}

inline void drawSilhouette(Scene& s, const Frame& f, float px, float py, float h, float fwd, float runDist,
                           float halfWorld, Color col, bool bold) {
    const int mode = f.mode;
    const float flip = f.flip ? -1.f : 1.f;
    const Axes& ax = axesOf(f.gframe);
    if (!(fwd > 0.05f)) fwd = 1.6f;
    const float tilt = (mode == 1 || mode == 4) ? std::atan2(f.vy * 0.225f, fwd) : 0.f;
    const float c = std::cos(tilt), sn = std::sin(tilt);
    auto P = [&](float lx, float ly, float& ox, float& oy) {
        ly *= flip;
        const float rx = lx * c - ly * sn, ry = lx * sn + ly * c;
        ox = px + (rx * ax.f[0] + ry * ax.l[0]) * h;
        oy = py + (rx * ax.f[1] + ry * ax.l[1]) * h;
    };

    const float fillA = (bold ? 0.35f : 0.25f) * col.a;
    const float lw = bold ? 0.85f : 0.65f;
    auto poly = [&](std::initializer_list<float> pts, bool border) {
        float v[24];
        int n = 0;
        auto it = pts.begin();
        while (it != pts.end() && n < 12) {
            const float lx = *it++, ly = *it++;
            P(lx, ly, v[2 * n], v[2 * n + 1]);
            ++n;
        }
        s.poly(v, n, withAlpha(col, fillA), border ? lw : 0.f, col);
    };
    auto line = [&](float x0, float y0, float x1, float y1, float w) {
        float a[2], b[2];
        P(x0, y0, a[0], a[1]); P(x1, y1, b[0], b[1]);
        s.seg(a[0], a[1], b[0], b[1], w, col);
    };
    auto arc = [&](float cx, float cy, float r, float a0, float a1) {
        float px0 = 0, py0 = 0;
        for (int k = 0; k <= 10; ++k) {
            const float a = a0 + (a1 - a0) * (float)k / 10.f;
            const float lx = cx + std::cos(a) * r, ly = cy + std::sin(a) * r;
            float qx, qy;
            P(lx, ly, qx, qy);
            if (k) s.seg(px0, py0, qx, qy, lw * 0.5f, col);
            px0 = qx; py0 = qy;
        }
    };
    switch (mode) {
        case 1:
            poly({-1, -.45f, .55f, -.45f, 1, 0, .55f, .45f, -1, .45f}, true);
            arc(-.05f, .45f, .45f, 0.f, kPi);
            break;
        case 2: {
            s.circle(px, py, h, withAlpha(col, fillA), lw, col);
            const float a = -runDist / std::max(1.f, halfWorld);
            s.seg(px, py, px + std::cos(a) * h, py + std::sin(a) * h, lw * 0.5f, col);
            break;
        }
        case 3:
            poly({-1, -.1f, -.55f, -.55f, .55f, -.55f, 1, -.1f, .55f, .1f, -.55f, .1f}, true);
            arc(0.f, .1f, .5f, 0.f, kPi);
            break;
        case 4:
            poly({-1, -.8f, 1, 0, -.45f, 0}, false);
            poly({1, 0, -1, .8f, -.45f, 0}, false);
            line(-1, -.8f, 1, 0, lw * 0.5f); line(1, 0, -1, .8f, lw * 0.5f);
            line(-1, .8f, -.45f, 0, lw * 0.5f); line(-.45f, 0, -1, -.8f, lw * 0.5f);
            break;
        case 5:
            poly({-.8f, -.55f, .8f, -.55f, .8f, .9f, -.8f, .9f}, true);
            poly({-.8f, -1, -.25f, -1, -.25f, -.55f, -.8f, -.55f}, false);
            poly({.25f, -1, .8f, -1, .8f, -.55f, .25f, -.55f}, false);
            poly({.05f, .25f, .8f, .25f, .8f, .6f, .05f, .6f}, false);
            break;
        case 6:
            poly({-.5f, -.4f, .5f, -.4f, .5f, .5f, -.5f, .5f}, true);
            line(-.5f, -.2f, -1, -.9f, lw * 0.5f); line(.5f, -.2f, 1, -.9f, lw * 0.5f);
            line(-.5f, .3f, -1, -.1f, lw * 0.5f); line(.5f, .3f, 1, -.1f, lw * 0.5f);
            break;
        case 7: {
            s.circle(px, py, h * .55f, withAlpha(col, fillA), lw, col);
            line(-1, .7f, 1, .7f, lw * 0.9f);
            break;
        }
        default:
            poly({-.85f, -.85f, .85f, -.85f, .85f, .85f, -.85f, .85f}, true);
            poly({.15f, .1f, .55f, .1f, .55f, .5f, .15f, .5f}, false);
    }
}

inline void drawPlayer(Scene& s, const View& v, const Frame& f, const Frame* prev, const Frame* next, Color col,
                       bool bold) {
    const float halfW = halfOf(f.mode, f.mini);
    const Axes& ax = axesOf(f.gframe);
    const float px = v.X(f.x), py = v.Y(f.y);
    const float half = std::max(1.0f, halfW * v.scale);
    const float h = std::max(half, 7.f * v.scale);

    {
        const Color c = withAlpha(col, 0.7f * col.a);
        const float t = 0.25f;
        s.seg(px - half, py - half, px + half, py - half, t, c); s.seg(px + half, py - half, px + half, py + half, t, c);
        s.seg(px + half, py + half, px - half, py + half, t, c); s.seg(px - half, py + half, px - half, py - half, t, c);
    }
    float fwd = 1.6f;
    auto along = [&](const Frame& a, const Frame& b) {
        return std::fabs((b.x - a.x) * ax.f[0] + (b.y - a.y) * ax.f[1]);
    };
    if (next && next->valid) fwd = along(f, *next);
    else if (prev && prev->valid) fwd = along(*prev, f);
    drawSilhouette(s, f, px, py, h, fwd, f.x * ax.f[0] + f.y * ax.f[1], halfW, col, bold);

    const float floorSide = f.flip ? 1.f : -1.f;
    if (f.og) {
        const float ex = px + ax.l[0] * floorSide * half, ey = py + ax.l[1] * floorSide * half;
        const float fx = ax.f[0] * half, fy = ax.f[1] * half;
        s.seg(ex - fx, ey - fy, ex + fx, ey + fy, 0.7f, col);
    }

    s.seg(px, py, px + ax.l[0] * f.vy * 2.5f * v.scale, py + ax.l[1] * f.vy * 2.5f * v.scale, 0.3f, col);
    if (f.dual && f.gframe == 0) {
        const float qx = v.X(f.x2 != 0.f ? f.x2 : f.x), qy = v.Y(f.y2);
        const Color c = withAlpha(col, 0.5f * col.a);
        const float t = 0.25f;
        s.seg(qx - half, qy - half, qx + half, qy - half, t, c); s.seg(qx + half, qy - half, qx + half, qy + half, t, c);
        s.seg(qx + half, qy + half, qx - half, qy + half, t, c); s.seg(qx - half, qy + half, qx - half, qy - half, t, c);
    }
}

inline void drawPath(Scene& s, const View& v, const Track& tr, long long t) {
    auto stroke = [&](long long from, long long to, int step, Color c, Color mc, float hw) {
        if (from < tr.first) from = tr.first;
        if (to > tr.last) to = tr.last;
        const Frame* a = nullptr;
        for (long long i = from; i <= to; i += step) {
            const Frame* b = tr.at(i);
            if (!b) { a = nullptr; continue; }
            if (a) s.seg(v.X(a->x), v.Y(a->y), v.X(b->x), v.Y(b->y), hw, b->model ? mc : c);
            a = b;
        }
    };
    stroke(t - 1500, t - 120, 4, pal::gd(0.22f), pal::model(0.22f), 0.25f);
    stroke(t - 120, t, 1, pal::gd(0.8f), pal::model(0.8f), 0.4f);
    stroke(t, t + 600, 3, hex(0x6fd08c, 0.35f), pal::model(0.35f), 0.25f);
}

inline void drawGhosts(Scene& s, const View& v, const std::vector<std::shared_ptr<const Ghost>>& ring, const Ghost* focus,
                       long long t) {
    const size_t n = ring.size();
    for (size_t i = 0; i < n; ++i) {
        const Ghost* g = ring[i].get();
        if (!g || g == focus || g->f.empty()) continue;
        const float age = n > 1 ? (float)i / (float)(n - 1) : 0.f;
        const float a = 0.55f - 0.35f * age;
        const long long from = g->first(), to = g->last();
        const int step = (to - from) > 2400 ? 6 : 3;
        const Frame* prev = nullptr;
        for (long long k = from; k <= to; k += step) {
            const Frame* b = g->at(k);
            if (!b) { prev = nullptr; continue; }
            if (prev) s.seg(v.X(prev->x), v.Y(prev->y), v.X(b->x), v.Y(b->y), 0.22f, pal::model(a));
            prev = b;
        }
        const Frame& e = g->f.back();
        const float ex = v.X(e.x), ey = v.Y(e.y), c = 1.6f * v.scale + 0.8f;
        s.seg(ex - c, ey - c, ex + c, ey + c, 0.25f, pal::model(a + 0.2f));
        s.seg(ex - c, ey + c, ex + c, ey - c, 0.25f, pal::model(a + 0.2f));

        if (const Frame* at = g->at(t)) drawPlayer(s, v, *at, g->at(t - 1), g->at(t + 1), pal::model(std::min(1.f, a + 0.15f)), false);
    }
}

struct FrameIn {
    const Level* level = nullptr;
    const Movers* movers = nullptr;
    const std::vector<int>* moverOf = nullptr;
    bool moversOfThisAttempt = false;
    const Track* track = nullptr;
    const std::vector<Mark>* marks = nullptr;

    const std::vector<std::shared_ptr<const Ghost>>* ghosts = nullptr;
    const Ghost* focus = nullptr;
    long long t = 0;
    long long a = 0, z = 0;
    float W = 0.f, H = 0.f;

    float zoom = 1.f;
    bool freeView = false;
    float freeCx = 0.f, freeCy = 0.f;
    struct VBox { float x0, x1, y0, y1; };
    const std::vector<VBox>* humanBoxes = nullptr;
    const std::vector<VBox>* phantomBoxes = nullptr;
    bool dragBox = false;
    float dragX0 = 0.f, dragY0 = 0.f, dragX1 = 0.f, dragY1 = 0.f;
};

struct Camera {
    float y = 0.f;
    bool on = false;
    View view;
    bool viewValid = false;
};

inline std::string buildFrame(Scene& S, const FrameIn& in, Camera& cam) {
    const float W = in.W, H = in.H;
    S.reset(Box{0.f, 0.f, W, H});
    S.rect(0.f, 0.f, W, H, Color{0.f, 0.f, 0.f, 0.72f});
    {
        const Color fr{1.f, 1.f, 1.f, 0.25f};
        S.seg(0.f, 0.3f, W, 0.3f, 0.3f, fr); S.seg(0.f, H - 0.3f, W, H - 0.3f, 0.3f, fr);
        S.seg(0.3f, 0.f, 0.3f, H, 0.3f, fr);  S.seg(W - 0.3f, 0.f, W - 0.3f, H, 0.3f, fr);
    }
    Frame held;
    bool gap = false;
    const Frame* f = in.track ? in.track->at(in.t) : nullptr;
    if (!f && in.track && in.track->nearest(in.t, held, gap)) f = &held;
    if (!f || !in.level) return "replay panel: nothing to show yet";
    const Level& L = *in.level;
    const Track& tr = *in.track;
    const Box clip{0.f, 0.f, W, H};

    const float scale = (W / 640.f) * std::max(0.05f, in.zoom);
    View v;
    v.scale = scale;
    v.px = W * 0.34f;
    v.py = H * 0.5f;
    v.cx = f->x;
    if (!cam.on) { cam.y = f->y; cam.on = true; }
    cam.y += (f->y - cam.y) * 0.12f;
    {
        const float lim = (H * 0.5f - 22.f) / scale;
        cam.y = std::max(f->y - lim, std::min(f->y + lim, cam.y));
    }
    v.cy = cam.y;
    if (in.freeView) {
        v.px = W * 0.5f;
        v.py = H * 0.5f;
        v.cx = in.freeCx;
        v.cy = in.freeCy;
    }
    cam.view = v;
    cam.viewValid = true;

    const bool haveMovers = in.movers && in.moverOf && in.moverOf->size() == L.objs.size();
    L.query(v.worldX0(clip) - 40.f, v.worldX1(clip) + 40.f, [&](int i) {
        if (haveMovers && (*in.moverOf)[(size_t)i] >= 0) return;
        const Obj& o = L.objs[(size_t)i];
        drawObject(S, v, o, staticPose(o), false);
    });
    if (haveMovers) {
        const float vx0 = v.worldX0(clip) - 40.f, vx1 = v.worldX1(clip) + 40.f;
        const float vy0 = v.worldY0(clip) - 40.f, vy1 = v.worldY1(clip) + 40.f;
        for (const Mover& m : in.movers->m) {
            if (m.bx1 < vx0 || m.bx0 > vx1 || m.by1 < vy0 || m.by0 > vy1) continue;
            const Obj& o = L.objs[(size_t)m.obj];
            drawObject(S, v, o, moverPose(o, m, in.t), true);
        }
    }

    {
        auto clampW = [](float a) { return std::max(-1.0e6f, std::min(1.0e6f, a)); };
        auto drawBoxes = [&](const std::vector<FrameIn::VBox>* bx, Color fill, Color line) {
            if (!bx) return;
            for (const FrameIn::VBox& b : *bx) {
                const float x0 = v.X(clampW(b.x0)), x1 = v.X(clampW(b.x1)), y0 = v.Y(clampW(b.y0)), y1 = v.Y(clampW(b.y1));
                if (x1 < 0.f || x0 > W || y1 < 0.f || y0 > H) continue;
                S.rect(x0, y0, x1, y1, fill);
                S.seg(x0, y0, x1, y0, 0.4f, line); S.seg(x1, y0, x1, y1, 0.4f, line);
                S.seg(x1, y1, x0, y1, 0.4f, line); S.seg(x0, y1, x0, y0, 0.4f, line);
            }
        };
        drawBoxes(in.phantomBoxes, Color{1.f, 0.62f, 0.12f, 0.20f}, Color{1.f, 0.62f, 0.12f, 0.85f});
        drawBoxes(in.humanBoxes, Color{1.f, 0.2f, 0.2f, 0.30f}, Color{1.f, 0.3f, 0.3f, 0.95f});
    }

    drawPath(S, v, tr, in.t);
    if (in.ghosts) drawGhosts(S, v, *in.ghosts, in.focus, in.t);
    if (const Frame* an = tr.modelFrom >= 0 ? tr.at(tr.modelFrom) : nullptr)
        S.circle(v.X(an->x), v.Y(an->y), 5.f * scale + 1.f, Color{}, 0.5f, pal::model(0.7f));
    int inStretch = 0;
    if (in.marks)
        for (const Mark& k : *in.marks) {
            if (k.t >= in.a && k.t <= in.z) ++inStretch;
            const long long d = k.t - in.t;
            if (d < -120 || d > 240) continue;
            const float a01 = d >= 0 ? 0.9f : 0.9f * (1.f + (float)d / 120.f);
            S.circle(v.X(k.x), v.Y(k.y), 14.f * scale + 2.f, Color{}, 0.5f, k.kill ? pal::killMark(a01) : pal::mark(a01));
        }
    drawPlayer(S, v, *f, tr.at(in.t - 1), tr.at(in.t + 1), f->model ? pal::model() : pal::gd(), true);
    if (in.dragBox) {
        const float x0 = std::min(in.dragX0, in.dragX1), x1 = std::max(in.dragX0, in.dragX1);
        const float y0 = std::min(in.dragY0, in.dragY1), y1 = std::max(in.dragY0, in.dragY1);
        const Color c{1.f, 1.f, 1.f, 0.9f};
        S.rect(x0, y0, x1, y1, Color{1.f, 1.f, 1.f, 0.12f});
        S.seg(x0, y0, x1, y0, 0.4f, c); S.seg(x1, y0, x1, y1, 0.4f, c); S.seg(x1, y1, x0, y1, 0.4f, c); S.seg(x0, y1, x0, y0, 0.4f, c);
    }

    {
        const float by0 = 1.2f, by1 = 4.2f, bx0 = 3.f, bx1 = W - 3.f;
        const float span = (float)std::max<long long>(1, in.z - in.a);
        S.rect(bx0, by0, bx1, by1, Color{1.f, 1.f, 1.f, 0.12f});
        const float px = bx0 + (bx1 - bx0) * (float)(in.t - in.a) / span;
        S.rect(bx0, by0, std::max(bx0 + 0.5f, px), by1, Color{0.43f, 0.82f, 0.55f, 0.55f});
        if (tr.modelFrom > in.a && tr.modelFrom <= in.z)
            S.rect(bx0 + (bx1 - bx0) * (float)(tr.modelFrom - in.a) / span, by0, bx1, by1, pal::model(0.3f));
        if (in.marks)
            for (const Mark& k : *in.marks) {
                if (k.t < in.a || k.t > in.z) continue;
                const float mx = bx0 + (bx1 - bx0) * (float)(k.t - in.a) / span;
                S.seg(mx, by0 - 0.6f, mx, by1 + 0.6f, 0.35f, k.kill ? pal::killMark() : pal::mark());
            }
        S.seg(px, by0 - 1.f, px, by1 + 1.f, 0.4f, Color{1.f, 1.f, 1.f, 0.9f});
    }

    const char* mv = !in.movers ? "as loaded" : (in.moversOfThisAttempt ? "recorded" : "another attempt's");
    char b[200];
    std::snprintf(b, sizeof(b), "%s%s  t %lld/%lld  x %.0f  %d correction%s  moving parts: %s",
                  f->model ? "planned path (the model)" : "GD path", gap ? " (no row at this tick: between its neighbours)" : "", in.t, in.z, (double)f->x, inStretch,
                  inStretch == 1 ? "" : "s", mv);
    return b;
}

}
}
